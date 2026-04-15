#include "uart.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// 內部函數宣告
static u64 uart_read(Device *dev, u64 offset, u8 size);
static void uart_write(Device *dev, u64 offset, u64 value, u8 size);
static void uart_reset_device(Device *dev);
static void uart_update(Device *dev, u64 cycles);

// 建立 UART 裝置
Device *uart_create(const char *name, u64 base_addr, u64 clock_hz) {
    (void)name;  // 避免未使用參數警告
    Device *dev = (Device *)calloc(1, sizeof(Device));
    if (!dev) {
        FATAL("Failed to allocate UART device");
    }
    
    UARTState *state = (UARTState *)calloc(1, sizeof(UARTState));
    if (!state) {
        free(dev);
        FATAL("Failed to allocate UART state");
    }
    
    // 設定裝置資訊
    dev->name = "uart";
    dev->base_addr = base_addr;
    dev->size = UART_SIZE;
    dev->read = uart_read;
    dev->write = uart_write;
    dev->reset = uart_reset_device;
    dev->update = uart_update;
    dev->priv = state;
    
    // 初始化 UART 狀態
    state->clock_hz = clock_hz;
    state->baud_rate = 115200;  // 預設鮑率
    
    // 重置裝置
    uart_reset_device(dev);
    
    INFO("UART %s created at 0x%016lx (clock: %lu Hz)", 
         dev->name, base_addr, clock_hz);
    
    return dev;
}

// 銷毀 UART 裝置
void uart_destroy(Device *dev) {
    if (!dev) return;
    
    if (dev->priv) {
        free(dev->priv);
    }
    
    if (dev->name) {
        free((void *)dev->name);
    }
    
    free(dev);
    INFO("UART destroyed");
}

// 重置 UART 裝置
static void uart_reset_device(Device *dev) {
    if (!dev || !dev->priv) return;
    
    UARTState *state = (UARTState *)dev->priv;
    
    // 重置暫存器
    state->rbr_thr = 0;
    state->ier = 0;
    state->iir_fcr = 0x01;  // IIR: 無中斷待處理
    state->lcr = 0;
    state->mcr = 0;
    state->lsr = LSR_THRE | LSR_TEMT;  // 發送器空
    state->msr = 0;
    state->scr = 0;
    state->dll = 0;
    state->dlm = 0;
    
    // 重置 FIFO
    memset(state->rx_fifo, 0, sizeof(state->rx_fifo));
    memset(state->tx_fifo, 0, sizeof(state->tx_fifo));
    state->rx_head = 0;
    state->rx_tail = 0;
    state->tx_head = 0;
    state->tx_tail = 0;
    
    // 重置狀態
    state->int_pending = false;
    state->int_type = 0;
    state->rx_count = 0;
    state->tx_count = 0;
    
    // 計算除數值
    u64 divisor = state->clock_hz / (state->baud_rate * 16);
    if (divisor > 0xFFFF) divisor = 0xFFFF;
    state->dll = divisor & 0xFF;
    state->dlm = (divisor >> 8) & 0xFF;
    
    DEBUG("UART %s reset, baud rate: %lu, divisor: 0x%04lx", 
          dev->name, state->baud_rate, divisor);
}

// UART 讀取
static u64 uart_read(Device *dev, u64 offset, u8 size) {
    if (!dev || !dev->priv || size != 1) {
        return 0;
    }
    
    UARTState *state = (UARTState *)dev->priv;
    u8 value = 0;
    
    // 檢查除數鎖存存取位元
    bool dlab = (state->lcr & LCR_DLAB) != 0;
    
    switch (offset) {
        case UART_RBR:  // 接收器緩衝器
            if (dlab) {
                value = state->dll;
            } else {
                if (state->rx_head != state->rx_tail) {
                    value = state->rx_fifo[state->rx_tail];
                    state->rx_tail = (state->rx_tail + 1) % 16;
                    
                    // 更新 FIFO 狀態
                    if (state->rx_head == state->rx_tail) {
                        state->lsr &= ~LSR_DR;  // 清除資料準備好
                    }
                    
                    // 清除接收器中斷
                    if (state->int_type == IIR_ID_RDA) {
                        state->int_pending = false;
                        state->iir_fcr = 0x01;  // 無中斷待處理
                    }
                }
            }
            break;
            
        case UART_IER:  // 中斷啟用暫存器
            if (dlab) {
                value = state->dlm;
            } else {
                value = state->ier;
            }
            break;
            
        case UART_IIR:  // 中斷識別暫存器
            value = state->iir_fcr;
            break;
            
        case UART_LCR:  // 線路控制暫存器
            value = state->lcr;
            break;
            
        case UART_MCR:  // 數據機控制暫存器
            value = state->mcr;
            break;
            
        case UART_LSR:  // 線路狀態暫存器
            value = state->lsr;
            // 總是設定發送器空位元
            value |= LSR_THRE | LSR_TEMT;
            break;
            
        case UART_MSR:  // 數據機狀態暫存器
            value = state->msr;
            break;
            
        case UART_SCR:  // 暫存暫存器
            value = state->scr;
            break;
            
        default:
            DEBUG("UART %s: read from unknown offset 0x%lx", dev->name, offset);
            break;
    }
    
    DEBUG("UART %s: read offset 0x%lx = 0x%02x", dev->name, offset, value);
    return value;
}

// UART 寫入
static void uart_write(Device *dev, u64 offset, u64 value, u8 size) {
    if (!dev || !dev->priv || size != 1) {
        return;
    }
    
    UARTState *state = (UARTState *)dev->priv;
    u8 val = (u8)value;
    
    // 檢查除數鎖存存取位元
    bool dlab = (state->lcr & LCR_DLAB) != 0;
    
    switch (offset) {
        case UART_THR:  // 發送器保持器
            if (dlab) {
                state->dll = val;
                // 重新計算鮑率
                u64 divisor = state->dlm << 8 | state->dll;
                if (divisor > 0) {
                    state->baud_rate = state->clock_hz / (divisor * 16);
                }
                DEBUG("UART %s: DLL set to 0x%02x, baud rate: %lu", 
                      dev->name, val, state->baud_rate);
            } else {
                // 將字元放入發送 FIFO
                state->tx_fifo[state->tx_head] = val;
                state->tx_head = (state->tx_head + 1) % 16;
                state->tx_count++;
                
                // 更新線路狀態
                state->lsr &= ~(LSR_THRE | LSR_TEMT);
                
                // 輸出字元到終端機
                putchar(val);
                fflush(stdout);
                
                // 設定發送器中斷
                if (state->ier & IER_ETBEI) {
                    state->int_pending = true;
                    state->int_type = IIR_ID_THRE;
                    state->iir_fcr = (state->int_type << 1) | 0x00;  // 有中斷待處理
                }
                
                DEBUG("UART %s: transmitted character 0x%02x ('%c')", 
                      dev->name, val, (val >= 32 && val < 127) ? val : '.');
            }
            break;
            
        case UART_IER:  // 中斷啟用暫存器
            if (dlab) {
                state->dlm = val;
                // 重新計算鮑率
                u64 divisor = state->dlm << 8 | state->dll;
                if (divisor > 0) {
                    state->baud_rate = state->clock_hz / (divisor * 16);
                }
                DEBUG("UART %s: DLM set to 0x%02x, baud rate: %lu", 
                      dev->name, val, state->baud_rate);
            } else {
                state->ier = val & 0x0F;
                DEBUG("UART %s: IER set to 0x%02x", dev->name, state->ier);
            }
            break;
            
        case UART_FCR:  // FIFO 控制暫存器
            state->iir_fcr = (state->iir_fcr & 0xC0) | (val & 0x3F);
            
            // 清除 FIFO
            if (val & FCR_CLEAR_RCVR) {
                state->rx_head = 0;
                state->rx_tail = 0;
                memset(state->rx_fifo, 0, sizeof(state->rx_fifo));
                state->lsr &= ~LSR_DR;
            }
            if (val & FCR_CLEAR_XMIT) {
                state->tx_head = 0;
                state->tx_tail = 0;
                memset(state->tx_fifo, 0, sizeof(state->tx_fifo));
                state->lsr |= LSR_THRE | LSR_TEMT;
            }
            
            DEBUG("UART %s: FCR set to 0x%02x", dev->name, state->iir_fcr);
            break;
            
        case UART_LCR:  // 線路控制暫存器
            state->lcr = val;
            DEBUG("UART %s: LCR set to 0x%02x", dev->name, state->lcr);
            break;
            
        case UART_MCR:  // 數據機控制暫存器
            state->mcr = val;
            DEBUG("UART %s: MCR set to 0x%02x", dev->name, state->mcr);
            break;
            
        case UART_SCR:  // 暫存暫存器
            state->scr = val;
            DEBUG("UART %s: SCR set to 0x%02x", dev->name, state->scr);
            break;
            
        default:
            DEBUG("UART %s: write to unknown offset 0x%lx = 0x%02x", 
                  dev->name, offset, val);
            break;
    }
}

// 更新 UART 狀態
static void uart_update(Device *dev, u64 cycles) {
    // 目前不需要週期更新
    (void)dev;
    (void)cycles;
}

// 從 UART 讀取字元
int uart_getc(Device *dev) {
    if (!dev || !dev->priv) {
        return -1;
    }
    
    UARTState *state = (UARTState *)dev->priv;
    
    if (state->rx_head == state->rx_tail) {
        return -1;  // 無資料
    }
    
    u8 c = state->rx_fifo[state->rx_tail];
    state->rx_tail = (state->rx_tail + 1) % 16;
    
    // 更新 FIFO 狀態
    if (state->rx_head == state->rx_tail) {
        state->lsr &= ~LSR_DR;  // 清除資料準備好
    }
    
    return c;
}

// 寫入字元到 UART
void uart_putc(Device *dev, u8 c) {
    if (!dev || !dev->priv) {
        return;
    }
    
    UARTState *state = (UARTState *)dev->priv;
    
    // 將字元放入接收 FIFO
    state->rx_fifo[state->rx_head] = c;
    state->rx_head = (state->rx_head + 1) % 16;
    state->rx_count++;
    
    // 更新線路狀態
    state->lsr |= LSR_DR;  // 設定資料準備好
    
    // 設定接收器中斷
    if (state->ier & IER_ERBFI) {
        state->int_pending = true;
        state->int_type = IIR_ID_RDA;
        state->iir_fcr = (state->int_type << 1) | 0x00;  // 有中斷待處理
    }
    
    DEBUG("UART %s: received character 0x%02x ('%c')", 
          dev->name, c, (c >= 32 && c < 127) ? c : '.');
}

// 檢查是否可以讀取字元
bool uart_can_getc(Device *dev) {
    if (!dev || !dev->priv) {
        return false;
    }
    
    UARTState *state = (UARTState *)dev->priv;
    return state->rx_head != state->rx_tail;
}

// 檢查是否可以寫入字元
bool uart_can_putc(Device *dev) {
    if (!dev || !dev->priv) {
        return false;
    }
    
    UARTState *state = (UARTState *)dev->priv;
    return ((state->tx_head + 1) % 16) != state->tx_tail;
}

// 檢查中斷
bool uart_check_interrupt(Device *dev) {
    if (!dev || !dev->priv) {
        return false;
    }
    
    UARTState *state = (UARTState *)dev->priv;
    return state->int_pending;
}

// 清除中斷
void uart_clear_interrupt(Device *dev) {
    if (!dev || !dev->priv) {
        return;
    }
    
    UARTState *state = (UARTState *)dev->priv;
    state->int_pending = false;
    state->iir_fcr = 0x01;  // 無中斷待處理
}

// 傾印 UART 狀態
void uart_dump_state(const Device *dev) {
    if (!dev || !dev->priv) {
        return;
    }
    
    const UARTState *state = (const UARTState *)dev->priv;
    
    printf("=== UART %s State ===\n", dev->name);
    printf("Base address: 0x%016lx\n", dev->base_addr);
    printf("Clock: %lu Hz, Baud rate: %lu\n", state->clock_hz, state->baud_rate);
    printf("\n");
    
    printf("Registers:\n");
    printf("  RBR/THR: 0x%02x\n", state->rbr_thr);
    printf("  IER:     0x%02x\n", state->ier);
    printf("  IIR/FCR: 0x%02x\n", state->iir_fcr);
    printf("  LCR:     0x%02x\n", state->lcr);
    printf("  MCR:     0x%02x\n", state->mcr);
    printf("  LSR:     0x%02x\n", state->lsr);
    printf("  MSR:     0x%02x\n", state->msr);
    printf("  SCR:     0x%02x\n", state->scr);
    printf("  DLL:     0x%02x\n", state->dll);
    printf("  DLM:     0x%02x\n", state->dlm);
    printf("\n");
    
    printf("FIFO Status:\n");
    printf("  RX FIFO: %u/%u bytes\n", 
           (state->rx_head - state->rx_tail + 16) % 16, 16);
    printf("  TX FIFO: %u/%u bytes\n", 
           (state->tx_head - state->tx_tail + 16) % 16, 16);
    printf("\n");
    
    printf("Statistics:\n");
    printf("  RX count: %lu\n", state->rx_count);
    printf("  TX count: %lu\n", state->tx_count);
    printf("  Interrupt pending: %s\n", state->int_pending ? "yes" : "no");
    printf("  Interrupt type: 0x%02x\n", state->int_type);
}