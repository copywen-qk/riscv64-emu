#ifndef PLIC_H
#define PLIC_H

#include "common.h"
#include "device.h"

// PLIC 記憶體映射位址 (RISC-V 標準)
#define PLIC_BASE_ADDR 0x0C000000
#define PLIC_SIZE 0x4000000

// PLIC 暫存器偏移
#define PLIC_PRIORITY_BASE 0x000000  // 中斷優先級暫存器 (每個中斷 4 位元組)
#define PLIC_PENDING_BASE 0x001000   // 中斷待處理暫存器 (每個字元 32 個中斷)
#define PLIC_ENABLE_BASE 0x002000    // 中斷啟用暫存器 (每個核心，每個字元 32 個中斷)
#define PLIC_THRESHOLD_BASE 0x200000 // 中斷閾值暫存器 (每個核心 4 位元組)
#define PLIC_CLAIM_BASE 0x200004     // 中斷宣告暫存器 (每個核心 4 位元組)

// PLIC 配置
#define PLIC_MAX_INTERRUPTS 1024     // 最大中斷數
#define PLIC_MAX_CORES 8             // 最大核心數

// PLIC 狀態
typedef struct {
    // 暫存器
    u32 priority[PLIC_MAX_INTERRUPTS];  // 中斷優先級
    u32 pending[PLIC_MAX_INTERRUPTS / 32];  // 中斷待處理位元圖
    u32 enable[PLIC_MAX_CORES][PLIC_MAX_INTERRUPTS / 32];  // 中斷啟用位元圖
    u32 threshold[PLIC_MAX_CORES];  // 中斷閾值
    u32 claim[PLIC_MAX_CORES];      // 中斷宣告
    
    // 狀態
    bool int_pending[PLIC_MAX_CORES];  // 中斷待處理標誌
    
    // 除錯
    u64 int_count[PLIC_MAX_CORES];  // 中斷計數
} PLICState;

// PLIC 函數
Device *plic_create(const char *name, u64 base_addr);
void plic_destroy(Device *dev);
void plic_reset(Device *dev);

// PLIC 操作
void plic_update(Device *dev, u64 cycles);
bool plic_check_interrupt(Device *dev, u32 core_id);
u32 plic_claim_interrupt(Device *dev, u32 core_id);
void plic_complete_interrupt(Device *dev, u32 core_id, u32 int_id);

// 中斷管理
void plic_set_interrupt(Device *dev, u32 int_id, bool pending);
void plic_set_priority(Device *dev, u32 int_id, u32 priority);
void plic_set_enable(Device *dev, u32 core_id, u32 int_id, bool enabled);
void plic_set_threshold(Device *dev, u32 core_id, u32 threshold);

// 除錯
void plic_dump_state(const Device *dev);

#endif // PLIC_H