#include "memory.h"
#include <stdlib.h>
#include <string.h>

// 建立記憶體
Memory *memory_create(u64 size, u64 base) {
    Memory *mem = (Memory *)calloc(1, sizeof(Memory));
    if (!mem) {
        FATAL("Failed to allocate memory structure");
    }
    
    mem->ram_size = size;
    mem->ram_base = base;
    mem->ram = (u8 *)calloc(1, size);
    
    if (!mem->ram) {
        free(mem);
        FATAL("Failed to allocate %lu bytes of RAM", size);
    }
    
    // 初始化 MMIO 匯流排
    mem->mmio_bus = NULL;
    
    // 初始化 MMU
    mem->mmu = NULL;
    
    // 初始化統計資訊
    mem->read_count = 0;
    mem->write_count = 0;
    mem->error_count = 0;
    
    INFO("Memory created: size=%lu bytes, base=0x%016lx", size, base);
    DEBUG("Memory struct at %p, RAM at %p", mem, mem->ram);
    return mem;
}

// 銷毀記憶體
void memory_destroy(Memory *mem) {
    if (mem) {
        if (mem->ram) {
            free(mem->ram);
        }
        // 注意：不銷毀 MMIO 匯流排或 MMU，由呼叫者管理
        free(mem);
        INFO("Memory destroyed");
    }
}

// 重置記憶體
void memory_reset(Memory *mem) {
    if (mem && mem->ram) {
        memset(mem->ram, 0, mem->ram_size);
        mem->read_count = 0;
        mem->write_count = 0;
        mem->error_count = 0;
        
        // 重置 MMIO 匯流排
        if (mem->mmio_bus) {
            mmio_reset(mem->mmio_bus);
        }
        
        // 重置 MMU
        if (mem->mmu) {
            mmu_reset(mem->mmu);
        }
        
        INFO("Memory reset");
    }
}

// 檢查位址對齊
bool paddr_is_aligned(u64 addr, u8 size) {
    switch (size) {
        case 1:  return true;  // 位元組永遠對齊
        case 2:  return (addr & 0x1) == 0;
        case 4:  return (addr & 0x3) == 0;
        case 8:  return (addr & 0x7) == 0;
        default: return false;
    }
}

// 檢查位址有效性
bool paddr_is_valid(const Memory *mem, u64 addr, u8 size) {
    if (!mem || !mem->ram) {
        DEBUG("Memory not initialized");
        return false;
    }
    
    // 檢查對齊
    if (!paddr_is_aligned(addr, size)) {
        DEBUG("Address 0x%016lx not aligned for size %u", addr, size);
        return false;
    }
    
    // 檢查 MMIO 裝置
    if (mem->mmio_bus) {
        Device *dev = mmio_find_device(mem->mmio_bus, addr);
        if (dev) {
            // MMIO 位址總是有效的
            return true;
        }
    }
    
    // 檢查 RAM 範圍
    u64 offset = addr - mem->ram_base;
    if (offset + size > mem->ram_size || offset + size < offset) {
        DEBUG("Address 0x%016lx out of bounds (offset=0x%lx, size=%u, ram_size=0x%lx)", 
              addr, offset, size, mem->ram_size);
        return false;
    }
    
    return true;
}

// 通用讀取函數
MemoryError paddr_read(Memory *mem, u64 addr, u64 *value, u8 size) {
    if (!mem || !mem->ram || !value) {
        return MEM_ERR_INVALID_ADDR;
    }
    
    // 檢查 MMIO 裝置
    if (mem->mmio_bus) {
        Device *dev = mmio_find_device(mem->mmio_bus, addr);
        if (dev) {
            *value = mmio_read(mem->mmio_bus, addr, size);
            mem->read_count++;
            return MEM_OK;
        }
    }
    
    // 檢查位址有效性
    if (!paddr_is_valid(mem, addr, size)) {
        mem->error_count++;
        return MEM_ERR_INVALID_ADDR;
    }
    
    u64 offset = addr - mem->ram_base;
    u8 *ptr = mem->ram + offset;
    
    // 根據大小讀取
    switch (size) {
        case 1:
            *value = *(u8 *)ptr;
            break;
        case 2:
            *value = *(u16 *)ptr;
            break;
        case 4:
            *value = *(u32 *)ptr;
            break;
        case 8:
            *value = *(u64 *)ptr;
            break;
        default:
            mem->error_count++;
            return MEM_ERR_INVALID_ADDR;
    }
    
    mem->read_count++;
    DEBUG("Read from 0x%016lx: size=%u, value=0x%016lx", addr, size, *value);
    return MEM_OK;
}

// 通用寫入函數
MemoryError paddr_write(Memory *mem, u64 addr, u64 value, u8 size) {
    if (!mem || !mem->ram) {
        return MEM_ERR_INVALID_ADDR;
    }
    
    // 檢查 MMIO 裝置
    if (mem->mmio_bus) {
        Device *dev = mmio_find_device(mem->mmio_bus, addr);
        if (dev) {
            mmio_write(mem->mmio_bus, addr, value, size);
            mem->write_count++;
            return MEM_OK;
        }
    }
    
    // 檢查位址有效性
    if (!paddr_is_valid(mem, addr, size)) {
        mem->error_count++;
        return MEM_ERR_INVALID_ADDR;
    }
    
    u64 offset = addr - mem->ram_base;
    u8 *ptr = mem->ram + offset;
    
    // 根據大小寫入
    switch (size) {
        case 1:
            *(u8 *)ptr = (u8)value;
            break;
        case 2:
            *(u16 *)ptr = (u16)value;
            break;
        case 4:
            *(u32 *)ptr = (u32)value;
            break;
        case 8:
            *(u64 *)ptr = value;
            break;
        default:
            mem->error_count++;
            return MEM_ERR_INVALID_ADDR;
    }
    
    mem->write_count++;
    DEBUG("Write to 0x%016lx: size=%u, value=0x%016lx", addr, size, value);
    return MEM_OK;
}

// 特定大小讀取函數
MemoryError paddr_read8(Memory *mem, u64 addr, u8 *value) {
    u64 temp;
    MemoryError err = paddr_read(mem, addr, &temp, 1);
    if (err == MEM_OK) {
        *value = (u8)temp;
    }
    return err;
}

MemoryError paddr_read16(Memory *mem, u64 addr, u16 *value) {
    u64 temp;
    MemoryError err = paddr_read(mem, addr, &temp, 2);
    if (err == MEM_OK) {
        *value = (u16)temp;
    }
    return err;
}

MemoryError paddr_read32(Memory *mem, u64 addr, u32 *value) {
    u64 temp;
    MemoryError err = paddr_read(mem, addr, &temp, 4);
    if (err == MEM_OK) {
        *value = (u32)temp;
    }
    return err;
}

MemoryError paddr_read64(Memory *mem, u64 addr, u64 *value) {
    return paddr_read(mem, addr, value, 8);
}

// 特定大小寫入函數
MemoryError paddr_write8(Memory *mem, u64 addr, u8 value) {
    return paddr_write(mem, addr, value, 1);
}

MemoryError paddr_write16(Memory *mem, u64 addr, u16 value) {
    return paddr_write(mem, addr, value, 2);
}

MemoryError paddr_write32(Memory *mem, u64 addr, u32 value) {
    return paddr_write(mem, addr, value, 4);
}

MemoryError paddr_write64(Memory *mem, u64 addr, u64 value) {
    return paddr_write(mem, addr, value, 8);
}

// 載入二進位檔案
MemoryError memory_load_binary(Memory *mem, u64 addr, const u8 *data, u64 size) {
    if (!mem || !mem->ram || !data) {
        DEBUG("memory_load_binary: invalid parameters");
        return MEM_ERR_INVALID_ADDR;
    }
    
    // 檢查位址範圍
    u64 offset = addr - mem->ram_base;
    DEBUG("memory_load_binary: addr=0x%016lx, base=0x%016lx, offset=0x%lx, size=%lu, ram_size=%lu", 
          addr, mem->ram_base, offset, size, mem->ram_size);
    
    if (offset + size > mem->ram_size || offset + size < offset) {
        DEBUG("memory_load_binary: out of bounds");
        mem->error_count++;
        return MEM_ERR_OUT_OF_BOUNDS;
    }
    
    // 複製資料
    memcpy(mem->ram + offset, data, size);
    mem->write_count += size;  // 近似值
    
    INFO("Loaded binary: addr=0x%016lx, size=%lu bytes", addr, size);
    return MEM_OK;
}

// 傾印記憶體內容
MemoryError memory_dump(Memory *mem, u64 addr, u64 size, FILE *stream) {
    if (!mem || !mem->ram || !stream) {
        return MEM_ERR_INVALID_ADDR;
    }
    
    // 檢查位址範圍
    u64 offset = addr - mem->ram_base;
    if (offset + size > mem->ram_size || offset + size < offset) {
        return MEM_ERR_OUT_OF_BOUNDS;
    }
    
    fprintf(stream, "Memory dump at 0x%016lx (%lu bytes):\n", addr, size);
    
    u8 *ptr = mem->ram + offset;
    for (u64 i = 0; i < size; i += 16) {
        fprintf(stream, "0x%016lx:", addr + i);
        
        // 顯示十六進位
        for (u64 j = 0; j < 16 && i + j < size; j++) {
            if (j % 4 == 0) fprintf(stream, " ");
            fprintf(stream, " %02x", ptr[i + j]);
        }
        
        // 填充空白
        for (u64 j = size - i; j < 16; j++) {
            if (j % 4 == 0) fprintf(stream, " ");
            fprintf(stream, "   ");
        }
        
        fprintf(stream, "  ");
        
        // 顯示 ASCII
        for (u64 j = 0; j < 16 && i + j < size; j++) {
            u8 c = ptr[i + j];
            fprintf(stream, "%c", (c >= 32 && c < 127) ? c : '.');
        }
        
        fprintf(stream, "\n");
    }
    
    return MEM_OK;
}

// 填充記憶體
MemoryError memory_fill(Memory *mem, u64 addr, u64 size, u8 value) {
    if (!mem || !mem->ram) {
        return MEM_ERR_INVALID_ADDR;
    }
    
    // 檢查位址範圍
    u64 offset = addr - mem->ram_base;
    if (offset + size > mem->ram_size || offset + size < offset) {
        mem->error_count++;
        return MEM_ERR_OUT_OF_BOUNDS;
    }
    
    memset(mem->ram + offset, value, size);
    mem->write_count += size;  // 近似值
    
    DEBUG("Memory fill: addr=0x%016lx, size=%lu, value=0x%02x", addr, size, value);
    return MEM_OK;
}

// 顯示統計資訊
void memory_print_stats(const Memory *mem) {
    if (!mem) return;
    
    printf("=== Memory Statistics ===\n");
    printf("RAM size:      %lu bytes (%.2f MB)\n", 
           mem->ram_size, (double)mem->ram_size / MiB);
    printf("RAM base:      0x%016lx\n", mem->ram_base);
    printf("Read count:    %lu\n", mem->read_count);
    printf("Write count:   %lu\n", mem->write_count);
    printf("Error count:   %lu\n", mem->error_count);
    printf("Usage:         %.2f%%\n", 
           memory_get_usage(mem) * 100.0);
}

// 取得記憶體使用率
u64 memory_get_usage(const Memory *mem) {
    if (!mem || !mem->ram || mem->ram_size == 0) {
        return 0;
    }
    
    // 簡單計算非零位元組比例
    u64 non_zero = 0;
    for (u64 i = 0; i < mem->ram_size; i++) {
        if (mem->ram[i] != 0) {
            non_zero++;
        }
    }
    
    return non_zero * 100 / mem->ram_size;
}

// MMIO 管理函數
void memory_set_mmio_bus(Memory *mem, MMIOBus *bus) {
    if (!mem) return;
    
    mem->mmio_bus = bus;
    INFO("MMIO bus set to %p", bus);
}

MMIOBus *memory_get_mmio_bus(const Memory *mem) {
    if (!mem) return NULL;
    return mem->mmio_bus;
}

// MMU 管理函數
void memory_set_mmu(Memory *mem, MMUState *mmu) {
    if (!mem) return;
    
    mem->mmu = mmu;
    INFO("MMU set to %p", mmu);
}

MMUState *memory_get_mmu(const Memory *mem) {
    if (!mem) return NULL;
    return mem->mmu;
}

// 虛擬記憶體讀取
MemoryError vaddr_read(Memory *mem, u64 vaddr, u64 *value, u8 size, PrivilegeLevel priv_level) {
    if (!mem || !value) {
        return MEM_ERR_INVALID_ADDR;
    }
    
    // 檢查 MMU
    if (mem->mmu) {
        u64 paddr;
        u8 permissions;
        u8 access_type = 1;  // 讀取
        
        int result = mmu_translate(mem->mmu, (void *)mem, vaddr, &paddr, access_type, priv_level, &permissions);
        if (result != 0) {
            mem->error_count++;
            if (result == -2) {
                return MEM_ERR_PAGE_FAULT;
            } else if (result == -3) {
                return MEM_ERR_PERMISSION;
            }
            return MEM_ERR_ACCESS_FAULT;
        }
        
        // 使用轉換後的實體位址
        return paddr_read(mem, paddr, value, size);
    }
    
    // 無 MMU：直接映射
    return paddr_read(mem, vaddr, value, size);
}

// 虛擬記憶體寫入
MemoryError vaddr_write(Memory *mem, u64 vaddr, u64 value, u8 size, PrivilegeLevel priv_level) {
    if (!mem) {
        return MEM_ERR_INVALID_ADDR;
    }
    
    // 檢查 MMU
    if (mem->mmu) {
        u64 paddr;
        u8 permissions;
        u8 access_type = 2;  // 寫入
        
        int result = mmu_translate(mem->mmu, (void *)mem, vaddr, &paddr, access_type, priv_level, &permissions);
        if (result != 0) {
            mem->error_count++;
            if (result == -2) {
                return MEM_ERR_PAGE_FAULT;
            } else if (result == -3) {
                return MEM_ERR_PERMISSION;
            }
            return MEM_ERR_ACCESS_FAULT;
        }
        
        // 使用轉換後的實體位址
        return paddr_write(mem, paddr, value, size);
    }
    
    // 無 MMU：直接映射
    return paddr_write(mem, vaddr, value, size);
}

// 虛擬記憶體特定大小讀取函數
MemoryError vaddr_read8(Memory *mem, u64 vaddr, u8 *value, PrivilegeLevel priv_level) {
    u64 temp;
    MemoryError err = vaddr_read(mem, vaddr, &temp, 1, priv_level);
    if (err == MEM_OK) {
        *value = (u8)temp;
    }
    return err;
}

MemoryError vaddr_read16(Memory *mem, u64 vaddr, u16 *value, PrivilegeLevel priv_level) {
    u64 temp;
    MemoryError err = vaddr_read(mem, vaddr, &temp, 2, priv_level);
    if (err == MEM_OK) {
        *value = (u16)temp;
    }
    return err;
}

MemoryError vaddr_read32(Memory *mem, u64 vaddr, u32 *value, PrivilegeLevel priv_level) {
    u64 temp;
    MemoryError err = vaddr_read(mem, vaddr, &temp, 4, priv_level);
    if (err == MEM_OK) {
        *value = (u32)temp;
    }
    return err;
}

MemoryError vaddr_read64(Memory *mem, u64 vaddr, u64 *value, PrivilegeLevel priv_level) {
    return vaddr_read(mem, vaddr, value, 8, priv_level);
}

// 虛擬記憶體特定大小寫入函數
MemoryError vaddr_write8(Memory *mem, u64 vaddr, u8 value, PrivilegeLevel priv_level) {
    return vaddr_write(mem, vaddr, value, 1, priv_level);
}

MemoryError vaddr_write16(Memory *mem, u64 vaddr, u16 value, PrivilegeLevel priv_level) {
    return vaddr_write(mem, vaddr, value, 2, priv_level);
}

MemoryError vaddr_write32(Memory *mem, u64 vaddr, u32 value, PrivilegeLevel priv_level) {
    return vaddr_write(mem, vaddr, value, 4, priv_level);
}

MemoryError vaddr_write64(Memory *mem, u64 vaddr, u64 value, PrivilegeLevel priv_level) {
    return vaddr_write(mem, vaddr, value, 8, priv_level);
}