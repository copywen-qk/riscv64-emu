#ifndef UART_H
#define UART_H

#include "common.h"
#include "device.h"

// UART 16550a 暫存器偏移
#define UART_RBR 0x00  // 接收器緩衝器 (讀取)
#define UART_THR 0x00  // 發送器保持器 (寫入)
#define UART_IER 0x01  // 中斷啟用暫存器
#define UART_IIR 0x02  // 中斷識別暫存器
#define UART_FCR 0x02  // FIFO 控制暫存器
#define UART_LCR 0x03  // 線路控制暫存器
#define UART_MCR 0x04  // 數據機控制暫存器
#define UART_LSR 0x05  // 線路狀態暫存器
#define UART_MSR 0x06  // 數據機狀態暫存器
#define UART_SCR 0x07  // 暫存暫存器

// UART 16550a 記憶體映射位址 (QEMU 標準)
#define UART_BASE_ADDR 0x10000000
#define UART_SIZE 0x100

// 線路狀態暫存器 (LSR) 位元
#define LSR_DR   0x01  // 資料準備好
#define LSR_OE   0x02  // 溢位錯誤
#define LSR_PE   0x04  // 同位檢查錯誤
#define LSR_FE   0x08  // 框架錯誤
#define LSR_BI   0x10  // 中斷
#define LSR_THRE 0x20  // 發送器保持器空
#define LSR_TEMT 0x40  // 發送器空
#define LSR_ERR  0x80  // 錯誤

// 中斷啟用暫存器 (IER) 位元
#define IER_ERBFI 0x01  // 啟用接收器資料可用中斷
#define IER_ETBEI 0x02  // 啟用發送器保持器空中斷
#define IER_ELSI  0x04  // 啟用接收器線路狀態中斷
#define IER_EDSSI 0x08  // 啟用數據機狀態中斷

// 中斷識別暫存器 (IIR) 位元
#define IIR_NO_INT  0x01  // 無中斷待處理
#define IIR_ID_MASK 0x0E  // 中斷識別遮罩
#define IIR_ID_MS   0x00  // 數據機狀態
#define IIR_ID_THRE 0x02  // 發送器保持器空
#define IIR_ID_RDA  0x04  // 接收器資料可用
#define IIR_ID_RLS  0x06  // 接收器線路狀態
#define IIR_ID_TO   0x0C  // 字元超時

// FIFO 控制暫存器 (FCR) 位元
#define FCR_ENABLE_FIFO 0x01  // 啟用 FIFO
#define FCR_CLEAR_RCVR  0x02  // 清除接收器 FIFO
#define FCR_CLEAR_XMIT  0x04  // 清除發送器 FIFO
#define FCR_DMA_MODE    0x08  // DMA 模式選擇
#define FCR_RCVR_TRIG_1 0x00  // 接收器觸發等級 1 位元組
#define FCR_RCVR_TRIG_4 0x40  // 接收器觸發等級 4 位元組
#define FCR_RCVR_TRIG_8 0x80  // 接收器觸發等級 8 位元組
#define FCR_RCVR_TRIG_14 0xC0 // 接收器觸發等級 14 位元組

// 線路控制暫存器 (LCR) 位元
#define LCR_WLS_MASK 0x03  // 字元長度遮罩
#define LCR_WLS_5    0x00  // 5 位元
#define LCR_WLS_6    0x01  // 6 位元
#define LCR_WLS_7    0x02  // 7 位元
#define LCR_WLS_8    0x03  // 8 位元
#define LCR_STB      0x04  // 停止位元數 (0=1, 1=1.5/2)
#define LCR_PEN      0x08  // 同位檢查啟用
#define LCR_EPS      0x10  // 偶數同位檢查選擇
#define LCR_SP       0x20  // 固定同位檢查位元
#define LCR_SBC      0x40  // 設定中斷控制
#define LCR_DLAB     0x80  // 除數鎖存存取位元

// 數據機控制暫存器 (MCR) 位元
#define MCR_DTR      0x01  // 資料終端就緒
#define MCR_RTS      0x02  // 要求發送
#define MCR_OUT1     0x04  // 輸出 1
#define MCR_OUT2     0x08  // 輸出 2 (通常用於啟用中斷)
#define MCR_LOOP     0x10  // 迴圈模式
#define MCR_AFE      0x20  // 自動流量控制啟用

// UART 狀態
typedef struct {
    // 暫存器
    u8 rbr_thr;     // 接收器緩衝器/發送器保持器
    u8 ier;         // 中斷啟用暫存器
    u8 iir_fcr;     // 中斷識別/FIFO 控制暫存器
    u8 lcr;         // 線路控制暫存器
    u8 mcr;         // 數據機控制暫存器
    u8 lsr;         // 線路狀態暫存器
    u8 msr;         // 數據機狀態暫存器
    u8 scr;         // 暫存暫存器
    
    // 除數鎖存器 (當 LCR_DLAB=1 時存取)
    u8 dll;         // 除數鎖存器低位元組
    u8 dlm;         // 除數鎖存器高位元組
    
    // FIFO 緩衝區
    u8 rx_fifo[16]; // 接收 FIFO
    u8 tx_fifo[16]; // 發送 FIFO
    u8 rx_head;     // 接收 FIFO 頭部
    u8 rx_tail;     // 接收 FIFO 尾部
    u8 tx_head;     // 發送 FIFO 頭部
    u8 tx_tail;     // 發送 FIFO 尾部
    
    // 狀態
    bool int_pending;  // 中斷待處理
    u8 int_type;       // 中斷類型
    u64 baud_rate;     // 鮑率
    u64 clock_hz;      // 時鐘頻率 (Hz)
    
    // 除錯
    u64 rx_count;      // 接收位元組計數
    u64 tx_count;      // 發送位元組計數
} UARTState;

// UART 函數
Device *uart_create(const char *name, u64 base_addr, u64 clock_hz);
void uart_destroy(Device *dev);
void uart_reset(Device *dev);

// UART 操作
void uart_putc(Device *dev, u8 c);
int uart_getc(Device *dev);
bool uart_can_getc(Device *dev);
bool uart_can_putc(Device *dev);

// 中斷處理
bool uart_check_interrupt(Device *dev);
void uart_clear_interrupt(Device *dev);

// 除錯
void uart_dump_state(const Device *dev);

#endif // UART_H