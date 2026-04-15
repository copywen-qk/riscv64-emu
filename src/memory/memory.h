#ifndef MEMORY_H
#define MEMORY_H

#include "../../include/common.h"
#include "../../include/device.h"
#include "../../include/mmu.h"

// 記憶體配置
#define RAM_SIZE (128 * MiB)      // 128MB RAM
#define RAM_BASE 0x80000000       // RISC-V 標準 RAM 起始位址

// 記憶體錯誤類型
typedef enum {
    MEM_OK = 0,
    MEM_ERR_INVALID_ADDR,
    MEM_ERR_ACCESS_FAULT,
    MEM_ERR_ALIGNMENT,
    MEM_ERR_OUT_OF_BOUNDS,
    MEM_ERR_PAGE_FAULT,
    MEM_ERR_PERMISSION
} MemoryError;

// 記憶體結構
typedef struct {
    u8 *ram;                     // RAM 記憶體
    u64 ram_size;                // RAM 大小
    u64 ram_base;                // RAM 基底位址
    
    // MMIO 匯流排
    MMIOBus *mmio_bus;
    
    // MMU
    MMUState *mmu;
    
    // 統計資訊
    u64 read_count;
    u64 write_count;
    u64 error_count;
} Memory;

// 記憶體管理函數
Memory *memory_create(u64 size, u64 base);
void memory_destroy(Memory *mem);
void memory_reset(Memory *mem);

// MMIO 管理
void memory_set_mmio_bus(Memory *mem, MMIOBus *bus);
MMIOBus *memory_get_mmio_bus(const Memory *mem);

// MMU 管理
void memory_set_mmu(Memory *mem, MMUState *mmu);
MMUState *memory_get_mmu(const Memory *mem);

// 虛擬記憶體存取
MemoryError vaddr_read(Memory *mem, u64 vaddr, u64 *value, u8 size, PrivilegeLevel priv_level);
MemoryError vaddr_write(Memory *mem, u64 vaddr, u64 value, u8 size, PrivilegeLevel priv_level);
MemoryError vaddr_read8(Memory *mem, u64 vaddr, u8 *value, PrivilegeLevel priv_level);
MemoryError vaddr_read16(Memory *mem, u64 vaddr, u16 *value, PrivilegeLevel priv_level);
MemoryError vaddr_read32(Memory *mem, u64 vaddr, u32 *value, PrivilegeLevel priv_level);
MemoryError vaddr_read64(Memory *mem, u64 vaddr, u64 *value, PrivilegeLevel priv_level);
MemoryError vaddr_write8(Memory *mem, u64 vaddr, u8 value, PrivilegeLevel priv_level);
MemoryError vaddr_write16(Memory *mem, u64 vaddr, u16 value, PrivilegeLevel priv_level);
MemoryError vaddr_write32(Memory *mem, u64 vaddr, u32 value, PrivilegeLevel priv_level);
MemoryError vaddr_write64(Memory *mem, u64 vaddr, u64 value, PrivilegeLevel priv_level);

// 實體位址讀寫
MemoryError paddr_read(Memory *mem, u64 addr, u64 *value, u8 size);
MemoryError paddr_write(Memory *mem, u64 addr, u64 value, u8 size);

// 特定大小的讀寫函數
MemoryError paddr_read8(Memory *mem, u64 addr, u8 *value);
MemoryError paddr_read16(Memory *mem, u64 addr, u16 *value);
MemoryError paddr_read32(Memory *mem, u64 addr, u32 *value);
MemoryError paddr_read64(Memory *mem, u64 addr, u64 *value);

MemoryError paddr_write8(Memory *mem, u64 addr, u8 value);
MemoryError paddr_write16(Memory *mem, u64 addr, u16 value);
MemoryError paddr_write32(Memory *mem, u64 addr, u32 value);
MemoryError paddr_write64(Memory *mem, u64 addr, u64 value);

// 記憶體操作
MemoryError memory_load_binary(Memory *mem, u64 addr, const u8 *data, u64 size);
MemoryError memory_dump(Memory *mem, u64 addr, u64 size, FILE *stream);
MemoryError memory_fill(Memory *mem, u64 addr, u64 size, u8 value);

// 除錯功能
void memory_print_stats(const Memory *mem);
u64 memory_get_usage(const Memory *mem);

// 位址檢查
bool paddr_is_valid(const Memory *mem, u64 addr, u8 size);
bool paddr_is_aligned(u64 addr, u8 size);

#endif // MEMORY_H