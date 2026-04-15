#include "elf.h"
#include "memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

// 位元組序轉換函數
static uint16_t elf_read16(const uint8_t *data, bool little_endian) {
    if (little_endian) {
        return data[0] | (data[1] << 8);
    } else {
        return (data[0] << 8) | data[1];
    }
}

static uint32_t elf_read32(const uint8_t *data, bool little_endian) {
    if (little_endian) {
        return data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);
    } else {
        return (data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];
    }
}

static uint64_t elf_read64(const uint8_t *data, bool little_endian) {
    if (little_endian) {
        return (uint64_t)data[0] |
               ((uint64_t)data[1] << 8) |
               ((uint64_t)data[2] << 16) |
               ((uint64_t)data[3] << 24) |
               ((uint64_t)data[4] << 32) |
               ((uint64_t)data[5] << 40) |
               ((uint64_t)data[6] << 48) |
               ((uint64_t)data[7] << 56);
    } else {
        return ((uint64_t)data[0] << 56) |
               ((uint64_t)data[1] << 48) |
               ((uint64_t)data[2] << 40) |
               ((uint64_t)data[3] << 32) |
               ((uint64_t)data[4] << 24) |
               ((uint64_t)data[5] << 16) |
               ((uint64_t)data[6] << 8) |
               (uint64_t)data[7];
    }
}

// 創建 ELF 載入器
ElfLoader *elf_loader_create(const char *filename) {
    ElfLoader *loader = calloc(1, sizeof(ElfLoader));
    if (!loader) {
        return NULL;
    }
    
    loader->filename = filename;
    loader->last_error = ELF_OK;
    loader->error_msg = NULL;
    loader->phdrs = NULL;
    
    return loader;
}

// 銷毀 ELF 載入器
void elf_loader_destroy(ElfLoader *loader) {
    if (!loader) return;
    
    if (loader->phdrs) {
        free(loader->phdrs);
    }
    
    free(loader);
}

// 獲取錯誤字串
const char *elf_error_string(ElfError error) {
    switch (error) {
        case ELF_OK: return "成功";
        case ELF_ERR_OPEN: return "無法開啟檔案";
        case ELF_ERR_READ: return "讀取檔案失敗";
        case ELF_ERR_MAGIC: return "無效的 ELF 魔數";
        case ELF_ERR_CLASS: return "不支援的 ELF 類別 (必須是 64 位元)";
        case ELF_ERR_DATA: return "不支援的位元組序 (必須是小端序)";
        case ELF_ERR_VERSION: return "不支援的 ELF 版本";
        case ELF_ERR_TYPE: return "不支援的 ELF 類型 (必須是可執行檔)";
        case ELF_ERR_MACHINE: return "不支援的機器架構 (必須是 RISC-V)";
        case ELF_ERR_PHDR: return "無效的程式標頭表";
        case ELF_ERR_LOAD: return "載入段失敗";
        case ELF_ERR_MEMORY: return "記憶體分配失敗";
        default: return "未知錯誤";
    }
}

// 載入 ELF 標頭
static ElfError elf_load_header(ElfLoader *loader, FILE *fp) {
    uint8_t ident[16];
    
    // 讀取 ELF 識別標記
    if (fread(ident, 1, sizeof(ident), fp) != sizeof(ident)) {
        return ELF_ERR_READ;
    }
    
    // 檢查魔數
    uint32_t magic = elf_read32(ident, true); // 魔數總是使用小端序
    if (magic != ELF_MAGIC) {
        return ELF_ERR_MAGIC;
    }
    
    // 檢查類別 (必須是 64 位元)
    if (ident[4] != 2) { // 2 = ELFCLASS64
        return ELF_ERR_CLASS;
    }
    
    // 檢查位元組序 (必須是小端序)
    if (ident[5] != 1) { // 1 = ELFDATA2LSB
        return ELF_ERR_DATA;
    }
    
    // 檢查版本
    if (ident[6] != EV_CURRENT) {
        return ELF_ERR_VERSION;
    }
    
    loader->is_64bit = true;
    loader->is_little_endian = true;
    
    // 讀取 ELF 標頭
    fseek(fp, 0, SEEK_SET);
    uint8_t header_data[sizeof(Elf64_Ehdr)];
    if (fread(header_data, 1, sizeof(header_data), fp) != sizeof(header_data)) {
        return ELF_ERR_READ;
    }
    
    // 解析 ELF 標頭
    Elf64_Ehdr *ehdr = &loader->ehdr;
    
    // 複製識別標記
    memcpy(&ehdr->e_ident_magic, ident, 4);
    ehdr->e_ident_class = ident[4];
    ehdr->e_ident_data = ident[5];
    ehdr->e_ident_version = ident[6];
    ehdr->e_ident_osabi = ident[7];
    ehdr->e_ident_abiversion = ident[8];
    memcpy(ehdr->e_ident_pad, &ident[9], 7);
    
    // 解析其他欄位
    ehdr->e_type = elf_read16(&header_data[16], loader->is_little_endian);
    ehdr->e_machine = elf_read16(&header_data[18], loader->is_little_endian);
    ehdr->e_version = elf_read32(&header_data[20], loader->is_little_endian);
    ehdr->e_entry = elf_read64(&header_data[24], loader->is_little_endian);
    ehdr->e_phoff = elf_read64(&header_data[32], loader->is_little_endian);
    ehdr->e_shoff = elf_read64(&header_data[40], loader->is_little_endian);
    ehdr->e_flags = elf_read32(&header_data[48], loader->is_little_endian);
    ehdr->e_ehsize = elf_read16(&header_data[52], loader->is_little_endian);
    ehdr->e_phentsize = elf_read16(&header_data[54], loader->is_little_endian);
    ehdr->e_phnum = elf_read16(&header_data[56], loader->is_little_endian);
    ehdr->e_shentsize = elf_read16(&header_data[58], loader->is_little_endian);
    ehdr->e_shnum = elf_read16(&header_data[60], loader->is_little_endian);
    ehdr->e_shstrndx = elf_read16(&header_data[62], loader->is_little_endian);
    
    // 檢查類型 (必須是可執行檔)
    if (ehdr->e_type != ET_EXEC) {
        return ELF_ERR_TYPE;
    }
    
    // 檢查機器架構 (必須是 RISC-V)
    if (ehdr->e_machine != EM_RISCV) {
        return ELF_ERR_MACHINE;
    }
    
    // 檢查版本
    if (ehdr->e_version != EV_CURRENT) {
        return ELF_ERR_VERSION;
    }
    
    loader->entry_point = ehdr->e_entry;
    
    return ELF_OK;
}

// 載入程式標頭表
static ElfError elf_load_program_headers(ElfLoader *loader, FILE *fp) {
    Elf64_Ehdr *ehdr = &loader->ehdr;
    
    // 檢查是否有程式標頭表
    if (ehdr->e_phnum == 0 || ehdr->e_phentsize == 0) {
        return ELF_OK; // 沒有程式標頭表是允許的
    }
    
    // 檢查程式標頭表大小是否正確
    if (ehdr->e_phentsize != sizeof(Elf64_Phdr)) {
        return ELF_ERR_PHDR;
    }
    
    // 分配記憶體儲存程式標頭表
    size_t phdrs_size = ehdr->e_phnum * sizeof(Elf64_Phdr);
    loader->phdrs = malloc(phdrs_size);
    if (!loader->phdrs) {
        return ELF_ERR_MEMORY;
    }
    
    // 定位到程式標頭表
    fseek(fp, ehdr->e_phoff, SEEK_SET);
    
    // 讀取每個程式標頭
    for (int i = 0; i < ehdr->e_phnum; i++) {
        uint8_t phdr_data[sizeof(Elf64_Phdr)];
        if (fread(phdr_data, 1, sizeof(phdr_data), fp) != sizeof(phdr_data)) {
            free(loader->phdrs);
            loader->phdrs = NULL;
            return ELF_ERR_READ;
        }
        
        Elf64_Phdr *phdr = &loader->phdrs[i];
        phdr->p_type = elf_read32(&phdr_data[0], loader->is_little_endian);
        phdr->p_flags = elf_read32(&phdr_data[4], loader->is_little_endian);
        phdr->p_offset = elf_read64(&phdr_data[8], loader->is_little_endian);
        phdr->p_vaddr = elf_read64(&phdr_data[16], loader->is_little_endian);
        phdr->p_paddr = elf_read64(&phdr_data[24], loader->is_little_endian);
        phdr->p_filesz = elf_read64(&phdr_data[32], loader->is_little_endian);
        phdr->p_memsz = elf_read64(&phdr_data[40], loader->is_little_endian);
        phdr->p_align = elf_read64(&phdr_data[48], loader->is_little_endian);
    }
    
    return ELF_OK;
}

// 載入 ELF 檔案
ElfError elf_loader_load(ElfLoader *loader) {
    if (!loader) {
        return ELF_ERR_MEMORY;
    }
    
    FILE *fp = fopen(loader->filename, "rb");
    if (!fp) {
        loader->last_error = ELF_ERR_OPEN;
        loader->error_msg = strerror(errno);
        return ELF_ERR_OPEN;
    }
    
    // 載入 ELF 標頭
    ElfError err = elf_load_header(loader, fp);
    if (err != ELF_OK) {
        loader->last_error = err;
        fclose(fp);
        return err;
    }
    
    // 載入程式標頭表
    err = elf_load_program_headers(loader, fp);
    if (err != ELF_OK) {
        loader->last_error = err;
        fclose(fp);
        return err;
    }
    
    fclose(fp);
    loader->last_error = ELF_OK;
    return ELF_OK;
}

// 將 ELF 載入到記憶體系統
ElfError elf_loader_load_into_memory(ElfLoader *loader, void *memory_system) {
    if (!loader || !memory_system) {
        return ELF_ERR_MEMORY;
    }
    
    Memory *memory = (Memory *)memory_system;
    Elf64_Ehdr *ehdr = &loader->ehdr;
    
    FILE *fp = fopen(loader->filename, "rb");
    if (!fp) {
        loader->last_error = ELF_ERR_OPEN;
        loader->error_msg = strerror(errno);
        return ELF_ERR_OPEN;
    }
    
    // 載入每個可載入段
    for (int i = 0; i < ehdr->e_phnum; i++) {
        Elf64_Phdr *phdr = &loader->phdrs[i];
        
        // 只處理 PT_LOAD 段
        if (phdr->p_type != PT_LOAD) {
            continue;
        }
        
        // 檢查段大小
        if (phdr->p_filesz > phdr->p_memsz) {
            fclose(fp);
            loader->last_error = ELF_ERR_LOAD;
            loader->error_msg = "段在檔案中的大小大於在記憶體中的大小";
            return ELF_ERR_LOAD;
        }
        
        // 定位到段資料
        fseek(fp, phdr->p_offset, SEEK_SET);
        
        // 讀取段資料到緩衝區
        uint8_t *buffer = malloc(phdr->p_filesz);
        if (!buffer) {
            fclose(fp);
            loader->last_error = ELF_ERR_MEMORY;
            return ELF_ERR_MEMORY;
        }
        
        if (fread(buffer, 1, phdr->p_filesz, fp) != phdr->p_filesz) {
            free(buffer);
            fclose(fp);
            loader->last_error = ELF_ERR_READ;
            return ELF_ERR_READ;
        }
        
        // 將段資料寫入記憶體
        uint64_t vaddr = phdr->p_vaddr;
        uint64_t paddr = phdr->p_paddr;
        
        // 優先使用實體位址，如果為 0 則使用虛擬位址
        uint64_t load_addr = (paddr != 0) ? paddr : vaddr;
        
        for (uint64_t j = 0; j < phdr->p_filesz; j++) {
            // 使用實體位址寫入記憶體
            if (paddr_write8(memory, load_addr + j, buffer[j]) != MEM_OK) {
                free(buffer);
                fclose(fp);
                loader->last_error = ELF_ERR_MEMORY;
                loader->error_msg = "寫入記憶體失敗";
                return ELF_ERR_MEMORY;
            }
        }
        
        free(buffer);
        
        // 初始化 BSS 區域 (p_memsz > p_filesz 的部分)
        if (phdr->p_memsz > phdr->p_filesz) {
            uint64_t bss_start = load_addr + phdr->p_filesz;
            uint64_t bss_size = phdr->p_memsz - phdr->p_filesz;
            
            for (uint64_t j = 0; j < bss_size; j++) {
                if (paddr_write8(memory, bss_start + j, 0) != MEM_OK) {
                    fclose(fp);
                    loader->last_error = ELF_ERR_MEMORY;
                    loader->error_msg = "初始化 BSS 區域失敗";
                    return ELF_ERR_MEMORY;
                }
            }
        }
        
        LOG(LOG_INFO, "載入段 %d: vaddr=0x%016llx, paddr=0x%016llx, filesz=%llu, memsz=%llu, flags=0x%x",
            i, (unsigned long long)vaddr, (unsigned long long)paddr,
            (unsigned long long)phdr->p_filesz, (unsigned long long)phdr->p_memsz,
            phdr->p_flags);
    }
    
    fclose(fp);
    loader->last_error = ELF_OK;
    return ELF_OK;
}

// 傾印 ELF 標頭
void elf_dump_header(const Elf64_Ehdr *ehdr) {
    printf("ELF 標頭:\n");
    printf("  魔數: 0x%08x\n", ehdr->e_ident_magic);
    printf("  類別: %s\n", ehdr->e_ident_class == 2 ? "64-bit" : "未知");
    printf("  位元組序: %s\n", ehdr->e_ident_data == 1 ? "小端序" : "未知");
    printf("  版本: %u\n", ehdr->e_ident_version);
    printf("  類型: 0x%04x\n", ehdr->e_type);
    printf("  機器架構: 0x%04x\n", ehdr->e_machine);
    printf("  ELF 版本: 0x%08x\n", ehdr->e_version);
    printf("  進入點: 0x%016llx\n", (unsigned long long)ehdr->e_entry);
    printf("  程式標頭表偏移: 0x%016llx\n", (unsigned long long)ehdr->e_phoff);
    printf("  節區標頭表偏移: 0x%016llx\n", (unsigned long long)ehdr->e_shoff);
    printf("  標誌: 0x%08x\n", ehdr->e_flags);
    printf("  ELF 標頭大小: %u\n", ehdr->e_ehsize);
    printf("  程式標頭表項目大小: %u\n", ehdr->e_phentsize);
    printf("  程式標頭表項目數量: %u\n", ehdr->e_phnum);
    printf("  節區標頭表項目大小: %u\n", ehdr->e_shentsize);
    printf("  節區標頭表項目數量: %u\n", ehdr->e_shnum);
    printf("  節區名稱字串表索引: %u\n", ehdr->e_shstrndx);
}

// 傾印程式標頭
void elf_dump_program_header(const Elf64_Phdr *phdr, int index) {
    printf("程式標頭 %d:\n", index);
    printf("  類型: 0x%08x", phdr->p_type);
    switch (phdr->p_type) {
        case PT_NULL: printf(" (PT_NULL)\n"); break;
        case PT_LOAD: printf(" (PT_LOAD)\n"); break;
        case PT_DYNAMIC: printf(" (PT_DYNAMIC)\n"); break;
        case PT_INTERP: printf(" (PT_INTERP)\n"); break;
        case PT_NOTE: printf(" (PT_NOTE)\n"); break;
        case PT_PHDR: printf(" (PT_PHDR)\n"); break;
        case PT_TLS: printf(" (PT_TLS)\n"); break;
        default: printf(" (未知)\n"); break;
    }
    
    printf("  標誌: 0x%08x", phdr->p_flags);
    if (phdr->p_flags & PF_R) printf(" R");
    if (phdr->p_flags & PF_W) printf(" W");
    if (phdr->p_flags & PF_X) printf(" X");
    printf("\n");
    
    printf("  檔案偏移: 0x%016llx\n", (unsigned long long)phdr->p_offset);
    printf("  虛擬位址: 0x%016llx\n", (unsigned long long)phdr->p_vaddr);
    printf("  實體位址: 0x%016llx\n", (unsigned long long)phdr->p_paddr);
    printf("  檔案大小: 0x%016llx\n", (unsigned long long)phdr->p_filesz);
    printf("  記憶體大小: 0x%016llx\n", (unsigned long long)phdr->p_memsz);
    printf("  對齊: 0x%016llx\n", (unsigned long long)phdr->p_align);
}