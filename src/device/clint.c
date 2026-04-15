#include "clint.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// 內部函數宣告
static u64 clint_read(Device *dev, u64 offset, u8 size);
static void clint_write(Device *dev, u64 offset, u64 value, u8 size);
static void clint_reset_device(Device *dev);
static void clint_update_device(Device *dev, u64 cycles);

// 建立 CLINT 裝置
Device *clint_create(const char *name, u64 base_addr, u64 clock_hz) {
    (void)name;  // 避免未使用參數警告
    Device *dev = (Device *)calloc(1, sizeof(Device));
    if (!dev) {
        FATAL("Failed to allocate CLINT device");
    }
    
    CLINTState *state = (CLINTState *)calloc(1, sizeof(CLINTState));
    if (!state) {
        free(dev);
        FATAL("Failed to allocate CLINT state");
    }
    
    // 設定裝置資訊
    dev->name = "clint";
    dev->base_addr = base_addr;
    dev->size = CLINT_SIZE;
    dev->read = clint_read;
    dev->write = clint_write;
    dev->reset = clint_reset_device;
    dev->update = clint_update_device;
    dev->priv = state;
    
    // 初始化 CLINT 狀態
    state->clock_hz = clock_hz;
    state->last_update = 0;
    
    // 重置裝置
    clint_reset_device(dev);
    
    INFO("CLINT %s created at 0x%016lx (clock: %lu Hz)", 
         dev->name, base_addr, clock_hz);
    
    return dev;
}

// 銷毀 CLINT 裝置
void clint_destroy(Device *dev) {
    if (!dev) return;
    
    if (dev->priv) {
        free(dev->priv);
    }
    
    if (dev->name) {
        free((void *)dev->name);
    }
    
    free(dev);
    INFO("CLINT destroyed");
}

// 重置 CLINT 裝置
static void clint_reset_device(Device *dev) {
    if (!dev || !dev->priv) return;
    
    CLINTState *state = (CLINTState *)dev->priv;
    
    // 重置暫存器
    state->msip = 0;
    state->mtimecmp = 0;
    state->mtime = 0;
    
    // 重置狀態
    state->timer_int_pending = false;
    state->sw_int_pending = false;
    state->last_update = 0;
    state->int_count = 0;
    
    DEBUG("CLINT %s reset", dev->name);
}

// CLINT 讀取
static u64 clint_read(Device *dev, u64 offset, u8 size) {
    if (!dev || !dev->priv) {
        return 0;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    u64 value = 0;
    
    // 更新計時器
    clint_update_device(dev, 0);
    
    switch (offset) {
        case CLINT_MSIP:  // 機器模式軟體中斷暫存器
            if (size == 4) {
                value = state->msip;
            }
            break;
            
        case CLINT_MTIMECMP:  // 機器模式計時器比較暫存器
            if (size == 8) {
                value = state->mtimecmp;
            }
            break;
            
        case CLINT_MTIME:  // 機器模式計時器暫存器
            if (size == 8) {
                value = state->mtime;
            }
            break;
            
        default:
            // 檢查是否在 MSIP 區域 (每個核心 4 位元組)
            if (offset < 0x4000 && (offset & 0x3) == 0) {
                // 目前只支援單核心，所以只處理第一個 MSIP
                if (offset == 0) {
                    value = state->msip;
                }
            }
            // 檢查是否在 MTIMECMP 區域 (每個核心 8 位元組)
            else if (offset >= 0x4000 && offset < 0xBFF8 && (offset & 0x7) == 0) {
                // 目前只支援單核心，所以只處理第一個 MTIMECMP
                if (offset == 0x4000) {
                    value = state->mtimecmp;
                }
            } else {
                DEBUG("CLINT %s: read from unknown offset 0x%lx (size %u)", 
                      dev->name, offset, size);
            }
            break;
    }
    
    DEBUG("CLINT %s: read offset 0x%lx = 0x%016lx (size %u)", 
          dev->name, offset, value, size);
    return value;
}

// CLINT 寫入
static void clint_write(Device *dev, u64 offset, u64 value, u8 size) {
    if (!dev || !dev->priv) {
        return;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    
    // 更新計時器
    clint_update_device(dev, 0);
    
    switch (offset) {
        case CLINT_MSIP:  // 機器模式軟體中斷暫存器
            if (size == 4) {
                state->msip = value & 0x1;  // 只有最低位有效
                state->sw_int_pending = (state->msip != 0);
                DEBUG("CLINT %s: MSIP set to 0x%08x, SW interrupt %s", 
                      dev->name, state->msip, state->sw_int_pending ? "pending" : "cleared");
            }
            break;
            
        case CLINT_MTIMECMP:  // 機器模式計時器比較暫存器
            if (size == 8) {
                state->mtimecmp = value;
                state->timer_int_pending = false;  // 清除計時器中斷
                DEBUG("CLINT %s: MTIMECMP set to 0x%016lx", dev->name, state->mtimecmp);
            }
            break;
            
        case CLINT_MTIME:  // 機器模式計時器暫存器
            if (size == 8) {
                state->mtime = value;
                DEBUG("CLINT %s: MTIME set to 0x%016lx", dev->name, state->mtime);
            }
            break;
            
        default:
            // 檢查是否在 MSIP 區域 (每個核心 4 位元組)
            if (offset < 0x4000 && (offset & 0x3) == 0) {
                // 目前只支援單核心，所以只處理第一個 MSIP
                if (offset == 0 && size == 4) {
                    state->msip = value & 0x1;
                    state->sw_int_pending = (state->msip != 0);
                    DEBUG("CLINT %s: MSIP[0] set to 0x%08x", dev->name, state->msip);
                }
            }
            // 檢查是否在 MTIMECMP 區域 (每個核心 8 位元組)
            else if (offset >= 0x4000 && offset < 0xBFF8 && (offset & 0x7) == 0) {
                // 目前只支援單核心，所以只處理第一個 MTIMECMP
                if (offset == 0x4000 && size == 8) {
                    state->mtimecmp = value;
                    state->timer_int_pending = false;  // 清除計時器中斷
                    DEBUG("CLINT %s: MTIMECMP[0] set to 0x%016lx", dev->name, state->mtimecmp);
                }
            } else {
                DEBUG("CLINT %s: write to unknown offset 0x%lx = 0x%016lx (size %u)", 
                      dev->name, offset, value, size);
            }
            break;
    }
    
    // 檢查計時器中斷
    clint_update_device(dev, 0);
}

// 更新 CLINT 狀態
static void clint_update_device(Device *dev, u64 cycles) {
    if (!dev || !dev->priv) {
        return;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    
    // 更新計時器
    if (cycles > state->last_update) {
        // 簡單的計時器更新：每個週期增加 1
        // 實際上應該根據時鐘頻率計算
        state->mtime += (cycles - state->last_update);
        state->last_update = cycles;
        
        // 檢查計時器中斷
        if (state->mtime >= state->mtimecmp && state->mtimecmp != 0) {
            if (!state->timer_int_pending) {
                state->timer_int_pending = true;
                state->int_count++;
                DEBUG("CLINT %s: timer interrupt triggered (mtime=0x%016lx, mtimecmp=0x%016lx)", 
                      dev->name, state->mtime, state->mtimecmp);
            }
        }
    }
}

// 檢查計時器中斷
bool clint_check_timer_interrupt(Device *dev) {
    if (!dev || !dev->priv) {
        return false;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    return state->timer_int_pending;
}

// 檢查軟體中斷
bool clint_check_sw_interrupt(Device *dev) {
    if (!dev || !dev->priv) {
        return false;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    return state->sw_int_pending;
}

// 清除計時器中斷
void clint_clear_timer_interrupt(Device *dev) {
    if (!dev || !dev->priv) {
        return;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    state->timer_int_pending = false;
    DEBUG("CLINT %s: timer interrupt cleared", dev->name);
}

// 清除軟體中斷
void clint_clear_sw_interrupt(Device *dev) {
    if (!dev || !dev->priv) {
        return;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    state->msip = 0;
    state->sw_int_pending = false;
    DEBUG("CLINT %s: software interrupt cleared", dev->name);
}

// 取得當前時間
u64 clint_get_time(Device *dev) {
    if (!dev || !dev->priv) {
        return 0;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    clint_update_device(dev, 0);
    return state->mtime;
}

// 設定時間
void clint_set_time(Device *dev, u64 time) {
    if (!dev || !dev->priv) {
        return;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    state->mtime = time;
    state->last_update = 0;  // 重置最後更新時間
    DEBUG("CLINT %s: time set to 0x%016lx", dev->name, time);
}

// 設定時間比較值
void clint_set_timecmp(Device *dev, u64 timecmp) {
    if (!dev || !dev->priv) {
        return;
    }
    
    CLINTState *state = (CLINTState *)dev->priv;
    state->mtimecmp = timecmp;
    state->timer_int_pending = false;  // 清除計時器中斷
    DEBUG("CLINT %s: timecmp set to 0x%016lx", dev->name, timecmp);
}

// 傾印 CLINT 狀態
void clint_dump_state(const Device *dev) {
    if (!dev || !dev->priv) {
        return;
    }
    
    const CLINTState *state = (const CLINTState *)dev->priv;
    
    printf("=== CLINT %s State ===\n", dev->name);
    printf("Base address: 0x%016lx\n", dev->base_addr);
    printf("Clock: %lu Hz\n", state->clock_hz);
    printf("\n");
    
    printf("Registers:\n");
    printf("  MSIP:      0x%08x\n", state->msip);
    printf("  MTIMECMP:  0x%016lx\n", state->mtimecmp);
    printf("  MTIME:     0x%016lx\n", state->mtime);
    printf("\n");
    
    printf("Status:\n");
    printf("  Timer interrupt pending: %s\n", 
           state->timer_int_pending ? "yes" : "no");
    printf("  Software interrupt pending: %s\n", 
           state->sw_int_pending ? "yes" : "no");
    printf("  Last update: %lu cycles\n", state->last_update);
    printf("  Interrupt count: %lu\n", state->int_count);
}