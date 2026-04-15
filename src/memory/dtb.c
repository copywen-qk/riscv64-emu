#include "dtb.h"
#include "memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

// 對齊函數
static uint32_t align_up(uint32_t value, uint32_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

// 確保緩衝區有足夠空間
static bool ensure_buffer_space(DtbBuilder *builder, uint32_t needed) {
    if (builder->pos + needed <= builder->buffer_size) {
        return true;
    }
    
    // 擴展緩衝區
    uint32_t new_size = builder->buffer_size * 2;
    if (new_size < builder->pos + needed) {
        new_size = align_up(builder->pos + needed, 4096);
    }
    
    uint8_t *new_buffer = realloc(builder->buffer, new_size);
    if (!new_buffer) {
        return false;
    }
    
    builder->buffer = new_buffer;
    builder->buffer_size = new_size;
    return true;
}

// 確保字串緩衝區有足夠空間
static bool ensure_strings_space(DtbBuilder *builder, uint32_t needed) {
    if (builder->strings_pos + needed <= builder->strings_size) {
        return true;
    }
    
    // 擴展字串緩衝區
    uint32_t new_size = builder->strings_size * 2;
    if (new_size < builder->strings_pos + needed) {
        new_size = align_up(builder->strings_pos + needed, 256);
    }
    
    char *new_strings = realloc(builder->strings, new_size);
    if (!new_strings) {
        return false;
    }
    
    builder->strings = new_strings;
    builder->strings_size = new_size;
    return true;
}

// 添加字串到字串表，返回偏移
static uint32_t add_string(DtbBuilder *builder, const char *str) {
    uint32_t len = strlen(str) + 1; // 包含 null 終止符
    
    // 檢查字串是否已經存在
    for (uint32_t i = 0; i < builder->strings_pos; i++) {
        if (strcmp(builder->strings + i, str) == 0) {
            return i;
        }
    }
    
    // 確保有足夠空間
    if (!ensure_strings_space(builder, len)) {
        return 0;
    }
    
    uint32_t offset = builder->strings_pos;
    memcpy(builder->strings + offset, str, len);
    builder->strings_pos += len;
    
    return offset;
}

// 創建 DTB 建構器
DtbBuilder *dtb_builder_create(uint32_t initial_size) {
    DtbBuilder *builder = calloc(1, sizeof(DtbBuilder));
    if (!builder) {
        return NULL;
    }
    
    // 初始化緩衝區大小
    if (initial_size < 4096) {
        initial_size = 4096;
    }
    
    builder->buffer_size = initial_size;
    builder->buffer = malloc(initial_size);
    if (!builder->buffer) {
        free(builder);
        return NULL;
    }
    
    // 初始化字串緩衝區
    builder->strings_size = 1024;
    builder->strings = malloc(1024);
    if (!builder->strings) {
        free(builder->buffer);
        free(builder);
        return NULL;
    }
    
    // 記錄區塊開始位置
    builder->struct_start = sizeof(DtbHeader) + 8; // 標頭 + 記憶體保留映射結束標記
    builder->strings_start = 0; // 稍後計算
    builder->mem_rsv_start = sizeof(DtbHeader);
    
    // 初始化位置
    builder->pos = 0;
    builder->strings_pos = 0;
    
    return builder;
}

// 銷毀 DTB 建構器
void dtb_builder_destroy(DtbBuilder *builder) {
    if (!builder) return;
    
    if (builder->buffer) {
        free(builder->buffer);
    }
    
    if (builder->strings) {
        free(builder->strings);
    }
    
    free(builder);
}

// 開始節點
bool dtb_builder_begin_node(DtbBuilder *builder, const char *name) {
    // 確保有足夠空間
    uint32_t name_len = strlen(name) + 1;
    uint32_t aligned_len = align_up(name_len, 4);
    uint32_t needed = 4 + aligned_len; // 標記 + 名稱 + 填充
    
    if (!ensure_buffer_space(builder, needed)) {
        return false;
    }
    
    // 寫入 FDT_BEGIN_NODE 標記
    uint32_t token = FDT_BEGIN_NODE;
    memcpy(builder->buffer + builder->pos, &token, 4);
    builder->pos += 4;
    
    // 寫入節點名稱
    memcpy(builder->buffer + builder->pos, name, name_len);
    builder->pos += aligned_len;
    
    return true;
}

// 結束節點
bool dtb_builder_end_node(DtbBuilder *builder) {
    // 確保有足夠空間
    if (!ensure_buffer_space(builder, 4)) {
        return false;
    }
    
    // 寫入 FDT_END_NODE 標記
    uint32_t token = FDT_END_NODE;
    memcpy(builder->buffer + builder->pos, &token, 4);
    builder->pos += 4;
    
    return true;
}

// 添加屬性 (通用函數)
static bool add_property(DtbBuilder *builder, const char *name, const void *data, uint32_t len) {
    // 確保有足夠空間
    uint32_t aligned_data_len = align_up(len, 4);
    uint32_t needed = 4 + 8 + aligned_data_len; // 標記 + 屬性標頭 + 數據
    
    if (!ensure_buffer_space(builder, needed)) {
        return false;
    }
    
    // 寫入 FDT_PROP 標記
    uint32_t token = FDT_PROP;
    memcpy(builder->buffer + builder->pos, &token, 4);
    builder->pos += 4;
    
    // 寫入屬性標頭
    FdtProp prop;
    prop.len = len;
    prop.nameoff = add_string(builder, name);
    memcpy(builder->buffer + builder->pos, &prop, 8);
    builder->pos += 8;
    
    // 寫入屬性數據
    if (len > 0) {
        memcpy(builder->buffer + builder->pos, data, len);
        builder->pos += aligned_data_len;
    }
    
    return true;
}

// 添加 32 位元整數屬性
bool dtb_builder_add_property_u32(DtbBuilder *builder, const char *name, uint32_t value) {
    return add_property(builder, name, &value, 4);
}

// 添加 64 位元整數屬性
bool dtb_builder_add_property_u64(DtbBuilder *builder, const char *name, uint64_t value) {
    // DTB 使用大端序儲存 64 位元值
    uint64_t be_value = __builtin_bswap64(value);
    return add_property(builder, name, &be_value, 8);
}

// 添加字串屬性
bool dtb_builder_add_property_string(DtbBuilder *builder, const char *name, const char *value) {
    uint32_t len = strlen(value) + 1; // 包含 null 終止符
    return add_property(builder, name, value, len);
}

// 添加字串列表屬性
bool dtb_builder_add_property_string_list(DtbBuilder *builder, const char *name, const char **values, uint32_t count) {
    // 計算總長度
    uint32_t total_len = 0;
    for (uint32_t i = 0; i < count; i++) {
        total_len += strlen(values[i]) + 1;
    }
    
    // 分配緩衝區
    char *buffer = malloc(total_len);
    if (!buffer) {
        return false;
    }
    
    // 複製所有字串
    uint32_t pos = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t len = strlen(values[i]) + 1;
        memcpy(buffer + pos, values[i], len);
        pos += len;
    }
    
    // 添加屬性
    bool result = add_property(builder, name, buffer, total_len);
    free(buffer);
    
    return result;
}

// 添加 reg 屬性 (位址和大小對)
bool dtb_builder_add_property_reg(DtbBuilder *builder, const char *name, uint64_t *addrs, uint64_t *sizes, uint32_t count) {
    // 每個項目包含 2 個 64 位元值 (位址和大小)
    uint32_t len = count * 2 * 8;
    uint8_t *buffer = malloc(len);
    if (!buffer) {
        return false;
    }
    
    // 轉換為大端序
    uint8_t *ptr = buffer;
    for (uint32_t i = 0; i < count; i++) {
        uint64_t be_addr = __builtin_bswap64(addrs[i]);
        uint64_t be_size = __builtin_bswap64(sizes[i]);
        memcpy(ptr, &be_addr, 8);
        ptr += 8;
        memcpy(ptr, &be_size, 8);
        ptr += 8;
    }
    
    // 添加屬性
    bool result = add_property(builder, name, buffer, len);
    free(buffer);
    
    return result;
}

// 添加空屬性
bool dtb_builder_add_property_empty(DtbBuilder *builder, const char *name) {
    return add_property(builder, name, NULL, 0);
}

// 完成 DTB 建構
uint8_t *dtb_builder_finalize(DtbBuilder *builder, uint32_t *size) {
    if (!builder || !builder->buffer) {
        return NULL;
    }
    
    // 寫入 FDT_END 標記
    if (!ensure_buffer_space(builder, 4)) {
        return NULL;
    }
    
    uint32_t token = FDT_END;
    memcpy(builder->buffer + builder->pos, &token, 4);
    builder->pos += 4;
    
    // 計算字串區塊開始位置
    builder->strings_start = align_up(builder->pos, 4);
    
    // 確保有足夠空間存放字串區塊
    uint32_t strings_aligned_size = align_up(builder->strings_pos, 4);
    uint32_t total_size = builder->strings_start + strings_aligned_size;
    
    if (!ensure_buffer_space(builder, total_size - builder->pos)) {
        return NULL;
    }
    
    // 複製字串區塊
    memcpy(builder->buffer + builder->strings_start, builder->strings, builder->strings_pos);
    builder->pos = builder->strings_start + strings_aligned_size;
    
    // 建立 DTB 標頭
    DtbHeader header;
    header.magic = DTB_MAGIC;
    header.totalsize = builder->pos;
    header.off_dt_struct = builder->struct_start;
    header.off_dt_strings = builder->strings_start;
    header.off_mem_rsvmap = builder->mem_rsv_start;
    header.version = 17; // DTB 版本 17
    header.last_comp_version = 16; // 最後相容版本 16
    header.boot_cpuid_phys = 0; // 啟動 CPU ID
    header.size_dt_strings = strings_aligned_size;
    header.size_dt_struct = builder->strings_start - builder->struct_start;
    
    // 計算記憶體保留映射大小 (只有結束標記)
    uint32_t mem_rsv_size = 16; // 兩個 64 位元 0 值
    
    // 調整偏移量
    header.off_dt_struct += sizeof(DtbHeader) + mem_rsv_size;
    header.off_dt_strings += sizeof(DtbHeader) + mem_rsv_size;
    header.off_mem_rsvmap = sizeof(DtbHeader);
    header.totalsize += sizeof(DtbHeader) + mem_rsv_size;
    
    // 創建最終緩衝區
    uint8_t *final_buffer = malloc(header.totalsize);
    if (!final_buffer) {
        return NULL;
    }
    
    // 複製標頭
    memcpy(final_buffer, &header, sizeof(DtbHeader));
    
    // 寫入記憶體保留映射 (只有結束標記)
    uint64_t zero = 0;
    memcpy(final_buffer + sizeof(DtbHeader), &zero, 8);
    memcpy(final_buffer + sizeof(DtbHeader) + 8, &zero, 8);
    
    // 複製結構區塊和字串區塊
    memcpy(final_buffer + sizeof(DtbHeader) + mem_rsv_size, builder->buffer, builder->pos);
    
    if (size) {
        *size = header.totalsize;
    }
    
    return final_buffer;
}

// 將 DTB 寫入記憶體
bool dtb_write_to_memory(void *memory_system, uint64_t address, uint8_t *dtb, uint32_t size) {
    if (!memory_system || !dtb || size == 0) {
        return false;
    }
    
    Memory *memory = (Memory *)memory_system;
    
    // 將 DTB 寫入記憶體
    for (uint32_t i = 0; i < size; i++) {
        if (paddr_write8(memory, address + i, dtb[i]) != MEM_OK) {
            LOG(LOG_ERROR, "無法寫入 DTB 到記憶體位址 0x%016llx", (unsigned long long)(address + i));
            return false;
        }
    }
    
    LOG(LOG_INFO, "DTB 已寫入記憶體位址 0x%016llx, 大小: %u 位元組", 
        (unsigned long long)address, size);
    
    return true;
}

// 創建預設 DTB (適用於 xv6-riscv)
uint8_t *dtb_create_default(uint32_t *size) {
    DtbBuilder *builder = dtb_builder_create(8192);
    if (!builder) {
        return NULL;
    }
    
    // 開始根節點
    if (!dtb_builder_begin_node(builder, "")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 添加根節點屬性
    if (!dtb_builder_add_property_u32(builder, "#address-cells", 2) ||
        !dtb_builder_add_property_u32(builder, "#size-cells", 2) ||
        !dtb_builder_add_property_string(builder, "compatible", "riscv-virtio") ||
        !dtb_builder_add_property_string(builder, "model", "riscv-virtio,qemu")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 添加 CPU 節點
    if (!dtb_builder_begin_node(builder, "cpus")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    if (!dtb_builder_add_property_u32(builder, "#address-cells", 1) ||
        !dtb_builder_add_property_u32(builder, "#size-cells", 0) ||
        !dtb_builder_add_property_u32(builder, "timebase-frequency", 10000000)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // CPU 0
    if (!dtb_builder_begin_node(builder, "cpu@0")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    const char *isa = "rv64imafdc";
    const char *mmu = "sv39";
    const char *compat[] = {"riscv", "riscv64"};
    
    if (!dtb_builder_add_property_u32(builder, "clock-frequency", 100000000) ||
        !dtb_builder_add_property_string(builder, "device_type", "cpu") ||
        !dtb_builder_add_property_string(builder, "status", "okay") ||
        !dtb_builder_add_property_string(builder, "riscv,isa", isa) ||
        !dtb_builder_add_property_string(builder, "mmu-type", mmu) ||
        !dtb_builder_add_property_u32(builder, "reg", 0) ||
        !dtb_builder_add_property_string_list(builder, "compatible", compat, 2)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 結束 CPU 0 節點
    if (!dtb_builder_end_node(builder)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 結束 cpus 節點
    if (!dtb_builder_end_node(builder)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 添加記憶體節點
    if (!dtb_builder_begin_node(builder, "memory@80000000")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    uint64_t mem_addr = 0x80000000;
    uint64_t mem_size = 128 * 1024 * 1024; // 128MB
    
    if (!dtb_builder_add_property_string(builder, "device_type", "memory") ||
        !dtb_builder_add_property_reg(builder, "reg", &mem_addr, &mem_size, 1)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 結束記憶體節點
    if (!dtb_builder_end_node(builder)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 添加 UART 節點
    if (!dtb_builder_begin_node(builder, "uart@10000000")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    uint64_t uart_addr = 0x10000000;
    uint64_t uart_size = 0x100;
    
    if (!dtb_builder_add_property_string(builder, "compatible", "ns16550a") ||
        !dtb_builder_add_property_reg(builder, "reg", &uart_addr, &uart_size, 1) ||
        !dtb_builder_add_property_u32(builder, "clock-frequency", 1843200) ||
        !dtb_builder_add_property_u32(builder, "interrupts", 10) ||
        !dtb_builder_add_property_string(builder, "status", "okay")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 結束 UART 節點
    if (!dtb_builder_end_node(builder)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 添加 CLINT 節點
    if (!dtb_builder_begin_node(builder, "clint@2000000")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    uint64_t clint_addr = 0x02000000;
    uint64_t clint_size = 0x10000;
    const char *clint_compat[] = {"riscv,clint0", "sifive,clint0"};
    
    if (!dtb_builder_add_property_string_list(builder, "compatible", clint_compat, 2) ||
        !dtb_builder_add_property_reg(builder, "reg", &clint_addr, &clint_size, 1) ||
        !dtb_builder_add_property_u32(builder, "interrupts-extended", 0x00030000) || // hart0 + M-mode
        !dtb_builder_add_property_u32(builder, "interrupts-extended", 0x00030001)) { // hart0 + S-mode
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 結束 CLINT 節點
    if (!dtb_builder_end_node(builder)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 添加 PLIC 節點
    if (!dtb_builder_begin_node(builder, "plic@c000000")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    uint64_t plic_addr = 0x0C000000;
    uint64_t plic_size = 0x4000000;
    const char *plic_compat[] = {"riscv,plic0", "sifive,plic-1.0.0"};
    
    if (!dtb_builder_add_property_string_list(builder, "compatible", plic_compat, 2) ||
        !dtb_builder_add_property_reg(builder, "reg", &plic_addr, &plic_size, 1) ||
        !dtb_builder_add_property_u32(builder, "riscv,ndev", 31) ||
        !dtb_builder_add_property_u32(builder, "interrupts-extended", 0x00030000) || // hart0 + M-mode
        !dtb_builder_add_property_u32(builder, "interrupts-extended", 0x00030001) || // hart0 + S-mode
        !dtb_builder_add_property_string(builder, "interrupt-controller", "") ||
        !dtb_builder_add_property_u32(builder, "#interrupt-cells", 1) ||
        !dtb_builder_add_property_string(builder, "#address-cells", "") ||
        !dtb_builder_add_property_empty(builder, "interrupt-parent")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 結束 PLIC 節點
    if (!dtb_builder_end_node(builder)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 添加 chosen 節點
    if (!dtb_builder_begin_node(builder, "chosen")) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 添加 bootargs (xv6 可能需要)
    const char *bootargs = "console=hvc0 earlycon=sbi";
    if (!dtb_builder_add_property_string(builder, "bootargs", bootargs) ||
        !dtb_builder_add_property_u64(builder, "rng-seed", 0x123456789abcdef0)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 結束 chosen 節點
    if (!dtb_builder_end_node(builder)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 結束根節點
    if (!dtb_builder_end_node(builder)) {
        dtb_builder_destroy(builder);
        return NULL;
    }
    
    // 完成 DTB 建構
    uint8_t *dtb = dtb_builder_finalize(builder, size);
    dtb_builder_destroy(builder);
    
    return dtb;
}

// 載入預設 DTB 到記憶體
bool dtb_load_default(void *memory_system, uint64_t address) {
    uint32_t size;
    uint8_t *dtb = dtb_create_default(&size);
    if (!dtb) {
        LOG(LOG_ERROR, "無法創建預設 DTB");
        return false;
    }
    
    bool result = dtb_write_to_memory(memory_system, address, dtb, size);
    free(dtb);
    
    return result;
}