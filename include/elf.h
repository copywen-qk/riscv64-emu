#ifndef ELF_H
#define ELF_H

#include <stdint.h>
#include <stdbool.h>
#include "common.h"

// ELF 識別標記
#define ELF_MAGIC 0x464C457F  // "\x7FELF"

// ELF 類型
typedef enum {
    ET_NONE   = 0,      // 無檔案類型
    ET_REL    = 1,      // 可重定位檔案
    ET_EXEC   = 2,      // 可執行檔案
    ET_DYN    = 3,      // 共享物件檔案
    ET_CORE   = 4       // 核心檔案
} ElfType;

// ELF 機器架構
typedef enum {
    EM_NONE   = 0,      // 無機器
    EM_RISCV  = 243     // RISC-V
} ElfMachine;

// ELF 版本
#define EV_CURRENT 1

// ELF 標頭結構 (64位元)
typedef struct {
    uint32_t e_ident_magic;      // ELF 識別標記 (0x7F 'E' 'L' 'F')
    uint8_t  e_ident_class;      // 檔案類別 (1=32位元, 2=64位元)
    uint8_t  e_ident_data;       // 位元組序 (1=小端序, 2=大端序)
    uint8_t  e_ident_version;    // ELF 版本
    uint8_t  e_ident_osabi;      // OS ABI
    uint8_t  e_ident_abiversion; // ABI 版本
    uint8_t  e_ident_pad[7];     // 填充
    uint16_t e_type;             // 檔案類型
    uint16_t e_machine;          // 機器架構
    uint32_t e_version;          // ELF 版本
    uint64_t e_entry;            // 進入點位址
    uint64_t e_phoff;            // 程式標頭表偏移
    uint64_t e_shoff;            // 節區標頭表偏移
    uint32_t e_flags;            // 處理器特定標誌
    uint16_t e_ehsize;           // ELF 標頭大小
    uint16_t e_phentsize;        // 程式標頭表項目大小
    uint16_t e_phnum;            // 程式標頭表項目數量
    uint16_t e_shentsize;        // 節區標頭表項目大小
    uint16_t e_shnum;            // 節區標頭表項目數量
    uint16_t e_shstrndx;         // 節區名稱字串表索引
} Elf64_Ehdr;

// 程式標頭類型
typedef enum {
    PT_NULL    = 0,     // 未使用
    PT_LOAD    = 1,     // 可載入段
    PT_DYNAMIC = 2,     // 動態連結資訊
    PT_INTERP  = 3,     // 解譯器路徑
    PT_NOTE    = 4,     // 輔助資訊
    PT_SHLIB   = 5,     // 保留
    PT_PHDR    = 6,     // 程式標頭表本身
    PT_TLS     = 7      // 執行緒本地儲存
} PType;

// 程式標頭標誌
#define PF_X 0x1  // 可執行
#define PF_W 0x2  // 可寫入
#define PF_R 0x4  // 可讀取

// 程式標頭結構 (64位元)
typedef struct {
    uint32_t p_type;    // 段類型
    uint32_t p_flags;   // 段標誌
    uint64_t p_offset;  // 段在檔案中的偏移
    uint64_t p_vaddr;   // 段在記憶體中的虛擬位址
    uint64_t p_paddr;   // 段在記憶體中的實體位址
    uint64_t p_filesz;  // 段在檔案中的大小
    uint64_t p_memsz;   // 段在記憶體中的大小
    uint64_t p_align;   // 段對齊
} Elf64_Phdr;

// ELF 載入器錯誤碼
typedef enum {
    ELF_OK = 0,
    ELF_ERR_OPEN,
    ELF_ERR_READ,
    ELF_ERR_MAGIC,
    ELF_ERR_CLASS,
    ELF_ERR_DATA,
    ELF_ERR_VERSION,
    ELF_ERR_TYPE,
    ELF_ERR_MACHINE,
    ELF_ERR_PHDR,
    ELF_ERR_LOAD,
    ELF_ERR_MEMORY
} ElfError;

// ELF 載入器狀態
typedef struct {
    const char *filename;      // ELF 檔案名稱
    Elf64_Ehdr ehdr;           // ELF 標頭
    Elf64_Phdr *phdrs;         // 程式標頭表
    uint64_t entry_point;      // 進入點位址
    bool is_64bit;             // 是否為 64 位元 ELF
    bool is_little_endian;     // 是否為小端序
    ElfError last_error;       // 最後錯誤碼
    const char *error_msg;     // 錯誤訊息
} ElfLoader;

// 函數宣告
ElfLoader *elf_loader_create(const char *filename);
void elf_loader_destroy(ElfLoader *loader);
ElfError elf_loader_load(ElfLoader *loader);
ElfError elf_loader_load_into_memory(ElfLoader *loader, void *memory_system);
const char *elf_error_string(ElfError error);
void elf_dump_header(const Elf64_Ehdr *ehdr);
void elf_dump_program_header(const Elf64_Phdr *phdr, int index);

#endif // ELF_H