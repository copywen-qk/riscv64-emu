#ifndef DTB_H
#define DTB_H

#include <stdint.h>
#include <stdbool.h>
#include "common.h"

// DTB 魔數
#define DTB_MAGIC 0xd00dfeed

// DTB 標頭結構
typedef struct {
    uint32_t magic;             // 魔數 (0xd00dfeed)
    uint32_t totalsize;         // 整個 DTB 的大小 (位元組)
    uint32_t off_dt_struct;     // 結構區塊的偏移
    uint32_t off_dt_strings;    // 字串區塊的偏移
    uint32_t off_mem_rsvmap;    // 記憶體保留映射的偏移
    uint32_t version;           // 版本
    uint32_t last_comp_version; // 最後相容版本
    uint32_t boot_cpuid_phys;   // 啟動 CPU 的實體 ID
    uint32_t size_dt_strings;   // 字串區塊的大小
    uint32_t size_dt_struct;    // 結構區塊的大小
} DtbHeader;

// DTB 節點類型
typedef enum {
    FDT_BEGIN_NODE = 0x00000001,
    FDT_END_NODE   = 0x00000002,
    FDT_PROP       = 0x00000003,
    FDT_NOP        = 0x00000004,
    FDT_END        = 0x00000009
} FdtToken;

// DTB 屬性結構
typedef struct {
    uint32_t len;      // 屬性值的長度
    uint32_t nameoff;  // 屬性名稱在字串區塊中的偏移
} FdtProp;

// DTB 建構器狀態
typedef struct {
    uint8_t *buffer;      // DTB 緩衝區
    uint32_t buffer_size; // 緩衝區大小
    uint32_t pos;         // 當前位置
    
    // 區塊指針
    uint32_t struct_start; // 結構區塊開始位置
    uint32_t strings_start; // 字串區塊開始位置
    uint32_t mem_rsv_start; // 記憶體保留映射開始位置
    
    // 字串表
    char *strings;        // 字串緩衝區
    uint32_t strings_pos; // 字串緩衝區位置
    uint32_t strings_size; // 字串緩衝區大小
} DtbBuilder;

// 函數宣告
DtbBuilder *dtb_builder_create(uint32_t initial_size);
void dtb_builder_destroy(DtbBuilder *builder);
bool dtb_builder_begin_node(DtbBuilder *builder, const char *name);
bool dtb_builder_end_node(DtbBuilder *builder);
bool dtb_builder_add_property_u32(DtbBuilder *builder, const char *name, uint32_t value);
bool dtb_builder_add_property_u64(DtbBuilder *builder, const char *name, uint64_t value);
bool dtb_builder_add_property_string(DtbBuilder *builder, const char *name, const char *value);
bool dtb_builder_add_property_string_list(DtbBuilder *builder, const char *name, const char **values, uint32_t count);
bool dtb_builder_add_property_reg(DtbBuilder *builder, const char *name, uint64_t *addrs, uint64_t *sizes, uint32_t count);
bool dtb_builder_add_property_empty(DtbBuilder *builder, const char *name);
uint8_t *dtb_builder_finalize(DtbBuilder *builder, uint32_t *size);
bool dtb_write_to_memory(void *memory_system, uint64_t address, uint8_t *dtb, uint32_t size);

// 預設 DTB 生成函數
uint8_t *dtb_create_default(uint32_t *size);
bool dtb_load_default(void *memory_system, uint64_t address);

#endif // DTB_H