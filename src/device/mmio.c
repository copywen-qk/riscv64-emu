#include "device.h"
#include <stdlib.h>
#include <string.h>

// 建立 MMIO 匯流排
MMIOBus *mmio_create(void) {
    MMIOBus *bus = (MMIOBus *)calloc(1, sizeof(MMIOBus));
    if (!bus) {
        FATAL("Failed to allocate MMIO bus");
    }
    
    bus->capacity = 16;
    bus->devices = (Device **)calloc(bus->capacity, sizeof(Device *));
    if (!bus->devices) {
        free(bus);
        FATAL("Failed to allocate device array");
    }
    
    INFO("MMIO bus created with capacity %u", bus->capacity);
    return bus;
}

// 銷毀 MMIO 匯流排
void mmio_destroy(MMIOBus *bus) {
    if (!bus) return;
    
    // 銷毀所有裝置
    for (u32 i = 0; i < bus->num_devices; i++) {
        if (bus->devices[i]) {
            if (bus->devices[i]->priv) {
                free(bus->devices[i]->priv);
            }
            free(bus->devices[i]);
        }
    }
    
    free(bus->devices);
    free(bus);
    INFO("MMIO bus destroyed");
}

// 重置所有裝置
void mmio_reset(MMIOBus *bus) {
    if (!bus) return;
    
    for (u32 i = 0; i < bus->num_devices; i++) {
        if (bus->devices[i] && bus->devices[i]->reset) {
            bus->devices[i]->reset(bus->devices[i]);
        }
    }
    
    INFO("MMIO bus reset");
}

// 擴展裝置陣列
static bool mmio_expand(MMIOBus *bus) {
    u32 new_capacity = bus->capacity * 2;
    Device **new_devices = (Device **)realloc(bus->devices, new_capacity * sizeof(Device *));
    if (!new_devices) {
        ERROR("Failed to expand device array to %u", new_capacity);
        return false;
    }
    
    // 初始化新的空間
    memset(new_devices + bus->capacity, 0, (new_capacity - bus->capacity) * sizeof(Device *));
    
    bus->devices = new_devices;
    bus->capacity = new_capacity;
    
    DEBUG("Expanded device array to capacity %u", new_capacity);
    return true;
}

// 註冊裝置
int mmio_register_device(MMIOBus *bus, Device *dev) {
    if (!bus || !dev) {
        ERROR("Invalid parameters");
        return -1;
    }
    
    // 檢查裝置名稱
    if (!dev->name || strlen(dev->name) == 0) {
        ERROR("Device must have a name");
        return -1;
    }
    
    // 檢查位址範圍衝突
    for (u32 i = 0; i < bus->num_devices; i++) {
        Device *existing = bus->devices[i];
        if (!existing) continue;
        
        // 檢查位址重疊
        u64 existing_end = existing->base_addr + existing->size - 1;
        u64 dev_end = dev->base_addr + dev->size - 1;
        
        if ((dev->base_addr >= existing->base_addr && dev->base_addr <= existing_end) ||
            (dev_end >= existing->base_addr && dev_end <= existing_end) ||
            (existing->base_addr >= dev->base_addr && existing->base_addr <= dev_end)) {
            ERROR("Device %s (0x%016lx-0x%016lx) overlaps with %s (0x%016lx-0x%016lx)",
                  dev->name, dev->base_addr, dev_end,
                  existing->name, existing->base_addr, existing_end);
            return -1;
        }
    }
    
    // 擴展陣列如果需要
    if (bus->num_devices >= bus->capacity) {
        if (!mmio_expand(bus)) {
            return -1;
        }
    }
    
    // 註冊裝置
    bus->devices[bus->num_devices++] = dev;
    
    INFO("Registered device %s at 0x%016lx (size: 0x%016lx)",
         dev->name, dev->base_addr, dev->size);
    
    return 0;
}

// 尋找處理指定位址的裝置
Device *mmio_find_device(MMIOBus *bus, u64 addr) {
    if (!bus) return NULL;
    
    for (u32 i = 0; i < bus->num_devices; i++) {
        Device *dev = bus->devices[i];
        if (!dev) continue;
        
        if (addr >= dev->base_addr && addr < dev->base_addr + dev->size) {
            return dev;
        }
    }
    
    return NULL;
}

// 取消註冊裝置
void mmio_unregister_device(MMIOBus *bus, const char *name) {
    if (!bus || !name) return;
    
    for (u32 i = 0; i < bus->num_devices; i++) {
        Device *dev = bus->devices[i];
        if (!dev) continue;
        
        if (strcmp(dev->name, name) == 0) {
            // 釋放裝置資源
            if (dev->priv) {
                free(dev->priv);
            }
            free(dev);
            
            // 移動後面的裝置向前
            for (u32 j = i; j < bus->num_devices - 1; j++) {
                bus->devices[j] = bus->devices[j + 1];
            }
            
            bus->devices[--bus->num_devices] = NULL;
            
            INFO("Unregistered device %s", name);
            return;
        }
    }
    
    WARN("Device %s not found", name);
}

// MMIO 讀取
u64 mmio_read(MMIOBus *bus, u64 addr, u8 size) {
    if (!bus) {
        DEBUG("MMIO read: bus is NULL");
        return 0;
    }
    
    Device *dev = mmio_find_device(bus, addr);
    if (!dev) {
        DEBUG("MMIO read: no device at address 0x%016lx", addr);
        return 0;
    }
    
    u64 offset = addr - dev->base_addr;
    
    if (!dev->read) {
        DEBUG("MMIO read: device %s has no read function", dev->name);
        return 0;
    }
    
    u64 value = dev->read(dev, offset, size);
    DEBUG("MMIO read from %s[0x%016lx] (offset 0x%lx): 0x%016lx (size %u)",
          dev->name, addr, offset, value, size);
    
    return value;
}

// MMIO 寫入
void mmio_write(MMIOBus *bus, u64 addr, u64 value, u8 size) {
    if (!bus) {
        DEBUG("MMIO write: bus is NULL");
        return;
    }
    
    Device *dev = mmio_find_device(bus, addr);
    if (!dev) {
        DEBUG("MMIO write: no device at address 0x%016lx", addr);
        return;
    }
    
    u64 offset = addr - dev->base_addr;
    
    if (!dev->write) {
        DEBUG("MMIO write: device %s has no write function", dev->name);
        return;
    }
    
    DEBUG("MMIO write to %s[0x%016lx] (offset 0x%lx): 0x%016lx (size %u)",
          dev->name, addr, offset, value, size);
    
    dev->write(dev, offset, value, size);
}

// 更新所有裝置
void mmio_update_all(MMIOBus *bus, u64 cycles) {
    if (!bus) return;
    
    for (u32 i = 0; i < bus->num_devices; i++) {
        Device *dev = bus->devices[i];
        if (!dev || !dev->update) continue;
        
        dev->update(dev, cycles);
    }
}

// 傾印所有裝置
void mmio_dump_devices(const MMIOBus *bus) {
    if (!bus) return;
    
    printf("=== MMIO Devices (%u registered) ===\n", bus->num_devices);
    
    for (u32 i = 0; i < bus->num_devices; i++) {
        Device *dev = bus->devices[i];
        if (!dev) continue;
        
        printf("  [%2u] %-20s: 0x%016lx - 0x%016lx (size: 0x%016lx)\n",
               i, dev->name, dev->base_addr,
               dev->base_addr + dev->size - 1, dev->size);
    }
}