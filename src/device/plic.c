#include "plic.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// 內部函數宣告
static u64 plic_read(Device *dev, u64 offset, u8 size);
static void plic_write(Device *dev, u64 offset, u64 value, u8 size);
static void plic_reset_device(Device *dev);
static void plic_update_device(Device *dev, u64 cycles);

// 輔助函數
static u32 plic_get_pending_interrupt(PLICState *state, u32 core_id);
static void plic_update_pending(PLICState *state, u32 core_id);

// 建立 PLIC 裝置
Device *plic_create(const char *name, u64 base_addr) {
    (void)name;  // 避免未使用參數警告
    Device *dev = (Device *)calloc(1, sizeof(Device));
    if (!dev) {
        FATAL("Failed to allocate PLIC device");
    }
    
    PLICState *state = (PLICState *)calloc(1, sizeof(PLICState));
    if (!state) {
        free(dev);
        FATAL("Failed to allocate PLIC state");
    }
    
    // 設定裝置資訊
    dev->name = "plic";
    dev->base_addr = base_addr;
    dev->size = PLIC_SIZE;
    dev->read = plic_read;
    dev->write = plic_write;
    dev->reset = plic_reset_device;
    dev->update = plic_update_device;
    dev->priv = state;
    
    // 重置裝置
    plic_reset_device(dev);
    
    INFO("PLIC %s created at 0x%016lx", dev->name, base_addr);
    
    return dev;
}

// 銷毀 PLIC 裝置
void plic_destroy(Device *dev) {
    if (!dev) return;
    
    if (dev->priv) {
        free(dev->priv);
    }
    
    if (dev->name) {
        free((void *)dev->name);
    }
    
    free(dev);
    INFO("PLIC destroyed");
}

// 重置 PLIC 裝置
static void plic_reset_device(Device *dev) {
    if (!dev || !dev->priv) return;
    
    PLICState *state = (PLICState *)dev->priv;
    
    // 重置暫存器
    memset(state->priority, 0, sizeof(state->priority));
    memset(state->pending, 0, sizeof(state->pending));
    memset(state->enable, 0, sizeof(state->enable));
    memset(state->threshold, 0, sizeof(state->threshold));
    memset(state->claim, 0, sizeof(state->claim));
    
    // 重置狀態
    memset(state->int_pending, 0, sizeof(state->int_pending));
    memset(state->int_count, 0, sizeof(state->int_count));
    
    DEBUG("PLIC %s reset", dev->name);
}

// PLIC 讀取
static u64 plic_read(Device *dev, u64 offset, u8 size) {
    if (!dev || !dev->priv || size != 4) {
        return 0;
    }
    
    PLICState *state = (PLICState *)dev->priv;
    u32 value = 0;
    
    // 計算相對偏移
    u64 rel_offset = offset;
    
    // 中斷優先級區域 (0x000000 - 0x000FFC)
    if (rel_offset < 0x1000) {
        u32 int_id = rel_offset / 4;
        if (int_id < PLIC_MAX_INTERRUPTS) {
            value = state->priority[int_id];
        }
    }
    // 中斷待處理區域 (0x001000 - 0x0010FC)
    else if (rel_offset >= 0x1000 && rel_offset < 0x1100) {
        u32 word_offset = (rel_offset - 0x1000) / 4;
        if (word_offset < PLIC_MAX_INTERRUPTS / 32) {
            value = state->pending[word_offset];
        }
    }
    // 中斷啟用區域 (0x002000 - 0x1FFFFC)
    else if (rel_offset >= 0x2000 && rel_offset < 0x200000) {
        u32 core_offset = (rel_offset - 0x2000);
        u32 core_id = core_offset / 0x80;  // 每個核心 0x80 位元組
        u32 word_offset = (core_offset % 0x80) / 4;
        
        if (core_id < PLIC_MAX_CORES && word_offset < PLIC_MAX_INTERRUPTS / 32) {
            value = state->enable[core_id][word_offset];
        }
    }
    // 中斷閾值區域 (0x200000 - 0x20001C)
    else if (rel_offset >= 0x200000 && rel_offset < 0x200020) {
        u32 core_offset = (rel_offset - 0x200000);
        if (core_offset % 0x1000 == 0) {  // 每個核心 0x1000 位元組間隔
            u32 core_id = core_offset / 0x1000;
            if (core_id < PLIC_MAX_CORES) {
                value = state->threshold[core_id];
            }
        }
    }
    // 中斷宣告區域 (0x200004 - 0x20001C)
    else if (rel_offset >= 0x200004 && rel_offset < 0x200020) {
        u32 core_offset = (rel_offset - 0x200004);
        if (core_offset % 0x1000 == 0) {  // 每個核心 0x1000 位元組間隔
            u32 core_id = core_offset / 0x1000;
            if (core_id < PLIC_MAX_CORES) {
                value = state->claim[core_id];
                if (value != 0) {
                    // 清除已宣告的中斷
                    u32 int_id = value;
                    if (int_id < PLIC_MAX_INTERRUPTS) {
                        u32 word = int_id / 32;
                        u32 bit = int_id % 32;
                        state->pending[word] &= ~(1 << bit);
                        
                        // 更新中斷待處理狀態
                        plic_update_pending(state, core_id);
                    }
                }
            }
        }
    } else {
        DEBUG("PLIC %s: read from unknown offset 0x%lx", dev->name, offset);
    }
    
    DEBUG("PLIC %s: read offset 0x%lx = 0x%08x", dev->name, offset, value);
    return value;
}

// PLIC 寫入
static void plic_write(Device *dev, u64 offset, u64 value, u8 size) {
    if (!dev || !dev->priv || size != 4) {
        return;
    }
    
    PLICState *state = (PLICState *)dev->priv;
    u32 val = (u32)value;
    
    // 計算相對偏移
    u64 rel_offset = offset;
    
    // 中斷優先級區域 (0x000000 - 0x000FFC)
    if (rel_offset < 0x1000) {
        u32 int_id = rel_offset / 4;
        if (int_id < PLIC_MAX_INTERRUPTS) {
            state->priority[int_id] = val & 0x7;  // 優先級為 0-7
            DEBUG("PLIC %s: priority[%u] = %u", dev->name, int_id, state->priority[int_id]);
            
            // 更新中斷待處理狀態
            for (u32 core_id = 0; core_id < PLIC_MAX_CORES; core_id++) {
                plic_update_pending(state, core_id);
            }
        }
    }
    // 中斷待處理區域 (0x001000 - 0x0010FC) - 唯讀
    else if (rel_offset >= 0x1000 && rel_offset < 0x1100) {
        DEBUG("PLIC %s: write to read-only pending register 0x%lx", dev->name, offset);
    }
    // 中斷啟用區域 (0x002000 - 0x1FFFFC)
    else if (rel_offset >= 0x2000 && rel_offset < 0x200000) {
        u32 core_offset = (rel_offset - 0x2000);
        u32 core_id = core_offset / 0x80;  // 每個核心 0x80 位元組
        u32 word_offset = (core_offset % 0x80) / 4;
        
        if (core_id < PLIC_MAX_CORES && word_offset < PLIC_MAX_INTERRUPTS / 32) {
            state->enable[core_id][word_offset] = val;
            DEBUG("PLIC %s: enable[%u][%u] = 0x%08x", 
                  dev->name, core_id, word_offset, val);
            
            // 更新中斷待處理狀態
            plic_update_pending(state, core_id);
        }
    }
    // 中斷閾值區域 (0x200000 - 0x20001C)
    else if (rel_offset >= 0x200000 && rel_offset < 0x200020) {
        u32 core_offset = (rel_offset - 0x200000);
        if (core_offset % 0x1000 == 0) {  // 每個核心 0x1000 位元組間隔
            u32 core_id = core_offset / 0x1000;
            if (core_id < PLIC_MAX_CORES) {
                state->threshold[core_id] = val & 0x7;  // 閾值為 0-7
                DEBUG("PLIC %s: threshold[%u] = %u", dev->name, core_id, state->threshold[core_id]);
                
                // 更新中斷待處理狀態
                plic_update_pending(state, core_id);
            }
        }
    }
    // 中斷宣告區域 (0x200004 - 0x20001C)
    else if (rel_offset >= 0x200004 && rel_offset < 0x200020) {
        u32 core_offset = (rel_offset - 0x200004);
        if (core_offset % 0x1000 == 0) {  // 每個核心 0x1000 位元組間隔
            u32 core_id = core_offset / 0x1000;
            if (core_id < PLIC_MAX_CORES) {
                // 完成中斷處理
                u32 int_id = val;
                if (int_id < PLIC_MAX_INTERRUPTS && int_id != 0) {
                    DEBUG("PLIC %s: complete interrupt %u for core %u", 
                          dev->name, int_id, core_id);
                }
            }
        }
    } else {
        DEBUG("PLIC %s: write to unknown offset 0x%lx = 0x%08x", 
              dev->name, offset, val);
    }
}

// 更新 PLIC 狀態
static void plic_update_device(Device *dev, u64 cycles) {
    // 目前不需要週期更新
    (void)dev;
    (void)cycles;
}

// 取得待處理的中斷
static u32 plic_get_pending_interrupt(PLICState *state, u32 core_id) {
    if (core_id >= PLIC_MAX_CORES) {
        return 0;
    }
    
    u32 max_priority = 0;
    u32 max_int_id = 0;
    
    // 掃描所有中斷
    for (u32 int_id = 1; int_id < PLIC_MAX_INTERRUPTS; int_id++) {
        u32 word = int_id / 32;
        u32 bit = int_id % 32;
        
        // 檢查中斷是否待處理且啟用
        if ((state->pending[word] & (1 << bit)) &&
            (state->enable[core_id][word] & (1 << bit))) {
            
            u32 priority = state->priority[int_id];
            
            // 檢查優先級是否超過閾值
            if (priority > state->threshold[core_id]) {
                if (priority > max_priority) {
                    max_priority = priority;
                    max_int_id = int_id;
                }
            }
        }
    }
    
    return max_int_id;
}

// 更新中斷待處理狀態
static void plic_update_pending(PLICState *state, u32 core_id) {
    if (core_id >= PLIC_MAX_CORES) {
        return;
    }
    
    u32 pending_int = plic_get_pending_interrupt(state, core_id);
    if (core_id < PLIC_MAX_CORES) {
        state->int_pending[core_id] = (pending_int != 0);
    }
    
    if (pending_int != 0 && core_id < PLIC_MAX_CORES) {
        state->claim[core_id] = pending_int;
    }
}

// 檢查中斷
bool plic_check_interrupt(Device *dev, u32 core_id) {
    if (!dev || !dev->priv || core_id >= PLIC_MAX_CORES) {
        return false;
    }
    
    PLICState *state = (PLICState *)dev->priv;
    return state->int_pending[core_id];
}

// 宣告中斷
u32 plic_claim_interrupt(Device *dev, u32 core_id) {
    if (!dev || !dev->priv || core_id >= PLIC_MAX_CORES) {
        return 0;
    }
    
    PLICState *state = (PLICState *)dev->priv;
    u32 int_id = state->claim[core_id];
    
    if (int_id != 0) {
        // 清除待處理位元
        u32 word = int_id / 32;
        u32 bit = int_id % 32;
        state->pending[word] &= ~(1 << bit);
        
        // 重置宣告暫存器
        state->claim[core_id] = 0;
        
        // 更新中斷待處理狀態
        plic_update_pending(state, core_id);
        
        state->int_count[core_id]++;
        DEBUG("PLIC %s: core %u claimed interrupt %u", dev->name, core_id, int_id);
    }
    
    return int_id;
}

// 完成中斷處理
void plic_complete_interrupt(Device *dev, u32 core_id, u32 int_id) {
    if (!dev || !dev->priv || core_id >= PLIC_MAX_CORES || int_id == 0) {
        return;
    }
    
    PLICState *state = (PLICState *)dev->priv;
    
    // 避免未使用參數警告
    (void)state;
    
    // 檢查中斷是否已完成
    if (int_id < PLIC_MAX_INTERRUPTS) {
        DEBUG("PLIC %s: core %u completed interrupt %u", dev->name, core_id, int_id);
    }
}

// 設定中斷狀態
void plic_set_interrupt(Device *dev, u32 int_id, bool pending) {
    if (!dev || !dev->priv || int_id >= PLIC_MAX_INTERRUPTS) {
        return;
    }
    
    PLICState *state = (PLICState *)dev->priv;
    u32 word = int_id / 32;
    u32 bit = int_id % 32;
    
    if (pending) {
        state->pending[word] |= (1 << bit);
    } else {
        state->pending[word] &= ~(1 << bit);
    }
    
    // 更新所有核心的中斷待處理狀態
    for (u32 core_id = 0; core_id < PLIC_MAX_CORES; core_id++) {
        plic_update_pending(state, core_id);
    }
    
    DEBUG("PLIC %s: interrupt %u %s", dev->name, int_id, 
          pending ? "set" : "cleared");
}

// 設定中斷優先級
void plic_set_priority(Device *dev, u32 int_id, u32 priority) {
    if (!dev || !dev->priv || int_id >= PLIC_MAX_INTERRUPTS) {
        return;
    }
    
    PLICState *state = (PLICState *)dev->priv;
    state->priority[int_id] = priority & 0x7;
    
    // 更新所有核心的中斷待處理狀態
    for (u32 core_id = 0; core_id < PLIC_MAX_CORES; core_id++) {
        plic_update_pending(state, core_id);
    }
    
    DEBUG("PLIC %s: priority[%u] = %u", dev->name, int_id, priority);
}

// 設定中斷啟用
void plic_set_enable(Device *dev, u32 core_id, u32 int_id, bool enabled) {
    if (!dev || !dev->priv || core_id >= PLIC_MAX_CORES || int_id >= PLIC_MAX_INTERRUPTS) {
        return;
    }
    
    PLICState *state = (PLICState *)dev->priv;
    u32 word = int_id / 32;
    u32 bit = int_id % 32;
    
    if (enabled) {
        state->enable[core_id][word] |= (1 << bit);
    } else {
        state->enable[core_id][word] &= ~(1 << bit);
    }
    
    // 更新中斷待處理狀態
    plic_update_pending(state, core_id);
    
    DEBUG("PLIC %s: enable[%u][%u] = %s", dev->name, core_id, int_id, 
          enabled ? "enabled" : "disabled");
}

// 設定中斷閾值
void plic_set_threshold(Device *dev, u32 core_id, u32 threshold) {
    if (!dev || !dev->priv || core_id >= PLIC_MAX_CORES) {
        return;
    }
    
    PLICState *state = (PLICState *)dev->priv;
    state->threshold[core_id] = threshold & 0x7;
    
    // 更新中斷待處理狀態
    plic_update_pending(state, core_id);
    
    DEBUG("PLIC %s: threshold[%u] = %u", dev->name, core_id, threshold);
}

// 傾印 PLIC 狀態
void plic_dump_state(const Device *dev) {
    if (!dev || !dev->priv) {
        return;
    }
    
    const PLICState *state = (const PLICState *)dev->priv;
    
    printf("=== PLIC %s State ===\n", dev->name);
    printf("Base address: 0x%016lx\n", dev->base_addr);
    printf("Max interrupts: %u\n", PLIC_MAX_INTERRUPTS);
    printf("Max cores: %u\n", PLIC_MAX_CORES);
    printf("\n");
    
    printf("Pending interrupts:\n");
    for (u32 i = 0; i < PLIC_MAX_INTERRUPTS / 32; i++) {
        if (state->pending[i] != 0) {
            printf("  Word[%u]: 0x%08x\n", i, state->pending[i]);
        }
    }
    printf("\n");
    
    printf("Core status:\n");
    for (u32 core_id = 0; core_id < PLIC_MAX_CORES; core_id++) {
        if (state->int_count[core_id] > 0 || state->int_pending[core_id]) {
            printf("  Core[%u]: threshold=%u, claim=0x%08x, pending=%s, count=%lu\n",
                   core_id, state->threshold[core_id], state->claim[core_id],
                   state->int_pending[core_id] ? "yes" : "no",
                   state->int_count[core_id]);
        }
    }
}