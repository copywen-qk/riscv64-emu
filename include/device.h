#ifndef DEVICE_H
#define DEVICE_H

#include "common.h"

// MMIO 裝置基礎結構
typedef struct Device Device;

// 裝置操作函數指針
typedef u64 (*DeviceReadFunc)(Device *dev, u64 offset, u8 size);
typedef void (*DeviceWriteFunc)(Device *dev, u64 offset, u64 value, u8 size);
typedef void (*DeviceResetFunc)(Device *dev);
typedef void (*DeviceUpdateFunc)(Device *dev, u64 cycles);

// 裝置結構
struct Device {
    const char *name;           // 裝置名稱
    u64 base_addr;              // 基底位址
    u64 size;                   // 裝置大小
    
    // 操作函數
    DeviceReadFunc read;
    DeviceWriteFunc write;
    DeviceResetFunc reset;
    DeviceUpdateFunc update;
    
    // 裝置特定資料
    void *priv;
};

// MMIO 管理器
typedef struct {
    Device **devices;           // 裝置陣列
    u32 num_devices;            // 裝置數量
    u32 capacity;               // 陣列容量
} MMIOBus;

// MMIO 函數
MMIOBus *mmio_create(void);
void mmio_destroy(MMIOBus *bus);
void mmio_reset(MMIOBus *bus);

// 裝置管理
int mmio_register_device(MMIOBus *bus, Device *dev);
Device *mmio_find_device(MMIOBus *bus, u64 addr);
void mmio_unregister_device(MMIOBus *bus, const char *name);

// MMIO 存取
u64 mmio_read(MMIOBus *bus, u64 addr, u8 size);
void mmio_write(MMIOBus *bus, u64 addr, u64 value, u8 size);

// 裝置更新
void mmio_update_all(MMIOBus *bus, u64 cycles);

// 裝置傾印
void mmio_dump_devices(const MMIOBus *bus);

#endif // DEVICE_H