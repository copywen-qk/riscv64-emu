#ifndef CLINT_H
#define CLINT_H

#include "common.h"
#include "device.h"

// CLINT 記憶體映射位址 (RISC-V 標準)
#define CLINT_BASE_ADDR 0x02000000
#define CLINT_SIZE 0x10000

// CLINT 暫存器偏移
#define CLINT_MSIP 0x0000  // 機器模式軟體中斷暫存器 (每個核心 4 位元組)
#define CLINT_MTIMECMP 0x4000  // 機器模式計時器比較暫存器 (每個核心 8 位元組)
#define CLINT_MTIME 0xBFF8  // 機器模式計時器暫存器 (8 位元組)

// CLINT 狀態
typedef struct {
    // 暫存器
    u32 msip;           // 機器模式軟體中斷暫存器
    u64 mtimecmp;       // 機器模式計時器比較暫存器
    u64 mtime;          // 機器模式計時器暫存器
    
    // 狀態
    bool timer_int_pending;  // 計時器中斷待處理
    bool sw_int_pending;     // 軟體中斷待處理
    
    // 時鐘
    u64 clock_hz;       // 時鐘頻率 (Hz)
    u64 last_update;    // 最後更新時間 (週期數)
    
    // 除錯
    u64 int_count;      // 中斷計數
} CLINTState;

// CLINT 函數
Device *clint_create(const char *name, u64 base_addr, u64 clock_hz);
void clint_destroy(Device *dev);
void clint_reset(Device *dev);

// CLINT 操作
void clint_update(Device *dev, u64 cycles);
bool clint_check_timer_interrupt(Device *dev);
bool clint_check_sw_interrupt(Device *dev);
void clint_clear_timer_interrupt(Device *dev);
void clint_clear_sw_interrupt(Device *dev);

// 計時器操作
u64 clint_get_time(Device *dev);
void clint_set_time(Device *dev, u64 time);
void clint_set_timecmp(Device *dev, u64 timecmp);

// 除錯
void clint_dump_state(const Device *dev);

#endif // CLINT_H