#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/elf.h"
#include "../include/common.h"
#include "../src/memory/memory.h"

// 簡單的測試 ELF 檔案生成
void create_test_elf(const char *filename) {
    FILE *fp = fopen(filename, "wb");
    if (!fp) {
        perror("Failed to create test ELF");
        return;
    }
    
    // 建立簡單的 ELF 標頭
    Elf64_Ehdr ehdr = {0};
    
    // ELF 識別標記
    ehdr.e_ident_magic = 0x464C457F; // "\x7FELF"
    ehdr.e_ident_class = 2;          // 64-bit
    ehdr.e_ident_data = 1;           // 小端序
    ehdr.e_ident_version = 1;        // EV_CURRENT
    ehdr.e_ident_osabi = 0;          // System V
    ehdr.e_ident_abiversion = 0;
    
    // ELF 標頭
    ehdr.e_type = 2;                 // ET_EXEC
    ehdr.e_machine = 243;            // EM_RISCV
    ehdr.e_version = 1;              // EV_CURRENT
    ehdr.e_entry = 0x80000000;       // 進入點
    ehdr.e_phoff = sizeof(Elf64_Ehdr); // 程式標頭表緊接在標頭後面
    ehdr.e_shoff = 0;                // 沒有節區標頭表
    ehdr.e_flags = 0;
    ehdr.e_ehsize = sizeof(Elf64_Ehdr);
    ehdr.e_phentsize = sizeof(Elf64_Phdr);
    ehdr.e_phnum = 1;                // 一個程式標頭
    ehdr.e_shentsize = 0;
    ehdr.e_shnum = 0;
    ehdr.e_shstrndx = 0;
    
    // 寫入 ELF 標頭
    fwrite(&ehdr, 1, sizeof(ehdr), fp);
    
    // 建立程式標頭
    Elf64_Phdr phdr = {0};
    phdr.p_type = 1;                 // PT_LOAD
    phdr.p_flags = 5;                // R + X
    phdr.p_offset = sizeof(Elf64_Ehdr) + sizeof(Elf64_Phdr);
    phdr.p_vaddr = 0x80000000;
    phdr.p_paddr = 0x80000000;
    phdr.p_filesz = 12;              // 3 條指令
    phdr.p_memsz = 12;
    phdr.p_align = 4096;
    
    // 寫入程式標頭
    fwrite(&phdr, 1, sizeof(phdr), fp);
    
    // 寫入測試指令
    // addi x1, x0, 42
    // addi x2, x0, 100
    // add x3, x1, x2
    uint32_t test_code[] = {
        0x02a00093,  // addi x1, x0, 42
        0x06400113,  // addi x2, x0, 100
        0x002081b3   // add x3, x1, x2
    };
    
    fwrite(test_code, 1, sizeof(test_code), fp);
    
    fclose(fp);
    printf("Test ELF created: %s\n", filename);
}

int main() {
    const char *test_elf = "test.elf";
    
    printf("=== Testing ELF Loader ===\n");
    
    // 建立測試 ELF 檔案
    create_test_elf(test_elf);
    
    // 測試 ELF 載入器
    ElfLoader *loader = elf_loader_create(test_elf);
    if (!loader) {
        fprintf(stderr, "Failed to create ELF loader\n");
        return EXIT_FAILURE;
    }
    
    ElfError err = elf_loader_load(loader);
    if (err != ELF_OK) {
        fprintf(stderr, "Failed to load ELF: %s\n", elf_error_string(err));
        elf_loader_destroy(loader);
        return EXIT_FAILURE;
    }
    
    printf("ELF loaded successfully\n");
    elf_dump_header(&loader->ehdr);
    
    if (loader->phdrs) {
        for (int i = 0; i < loader->ehdr.e_phnum; i++) {
            elf_dump_program_header(&loader->phdrs[i], i);
        }
    }
    
    // 測試載入到記憶體
    Memory *mem = memory_create(128 * 1024 * 1024, 0x80000000);
    if (!mem) {
        fprintf(stderr, "Failed to create memory\n");
        elf_loader_destroy(loader);
        return EXIT_FAILURE;
    }
    
    err = elf_loader_load_into_memory(loader, mem);
    if (err != ELF_OK) {
        fprintf(stderr, "Failed to load ELF into memory: %s\n", elf_error_string(err));
        memory_destroy(mem);
        elf_loader_destroy(loader);
        return EXIT_FAILURE;
    }
    
    printf("ELF loaded into memory successfully\n");
    
    // 驗證記憶體內容
    printf("Verifying memory content at 0x80000000:\n");
    for (int i = 0; i < 12; i += 4) {
        uint32_t inst;
        if (paddr_read32(mem, 0x80000000 + i, &inst) == MEM_OK) {
            printf("  0x%08x: 0x%08x\n", 0x80000000 + i, inst);
        }
    }
    
    // 清理
    memory_destroy(mem);
    elf_loader_destroy(loader);
    
    // 刪除測試檔案
    remove(test_elf);
    
    printf("=== ELF Loader Test Completed ===\n");
    return EXIT_SUCCESS;
}