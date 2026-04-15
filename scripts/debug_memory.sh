#!/bin/bash

# 記憶體除錯腳本

set -e

echo "=== 記憶體除錯 ==="
echo ""

# 創建一個簡單的測試程式來檢查記憶體載入
cat > debug_test.c << 'EOF'
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

int main() {
    // 讀取 xv6 核心檔案
    FILE *f = fopen("../xv6-riscv/kernel/kernel", "rb");
    if (!f) {
        printf("無法打開檔案\n");
        return 1;
    }
    
    // 讀取 ELF 標頭
    uint8_t header[64];
    fread(header, 1, 64, f);
    
    // 檢查魔數
    if (header[0] != 0x7f || header[1] != 'E' || header[2] != 'L' || header[3] != 'F') {
        printf("不是有效的 ELF 檔案\n");
        fclose(f);
        return 1;
    }
    
    // 讀取程式標頭表偏移
    uint64_t phoff = *(uint64_t*)(header + 0x20);
    uint16_t phentsize = *(uint16_t*)(header + 0x36);
    uint16_t phnum = *(uint16_t*)(header + 0x38);
    
    printf("程式標頭表偏移: 0x%lx\n", phoff);
    printf("程式標頭表項目大小: %d\n", phentsize);
    printf("程式標頭表項目數量: %d\n", phnum);
    
    // 讀取程式標頭
    fseek(f, phoff, SEEK_SET);
    
    for (int i = 0; i < phnum; i++) {
        uint8_t phdr[56];
        fread(phdr, 1, 56, f);
        
        uint32_t type = *(uint32_t*)phdr;
        uint64_t offset = *(uint64_t*)(phdr + 0x08);
        uint64_t vaddr = *(uint64_t*)(phdr + 0x10);
        uint64_t paddr = *(uint64_t*)(phdr + 0x18);
        uint64_t filesz = *(uint64_t*)(phdr + 0x20);
        uint64_t memsz = *(uint64_t*)(phdr + 0x28);
        uint32_t flags = *(uint32_t*)(phdr + 0x30);
        
        if (type == 1) { // PT_LOAD
            printf("\nPT_LOAD 段 %d:\n", i);
            printf("  檔案偏移: 0x%lx\n", offset);
            printf("  虛擬位址: 0x%lx\n", vaddr);
            printf("  實體位址: 0x%lx\n", paddr);
            printf("  檔案大小: 0x%lx (%lu 位元組)\n", filesz, filesz);
            printf("  記憶體大小: 0x%lx (%lu 位元組)\n", memsz, memsz);
            printf("  標誌: 0x%x\n", flags);
            
            // 讀取前 16 位元組的內容
            fseek(f, offset, SEEK_SET);
            uint8_t data[16];
            fread(data, 1, 16, f);
            
            printf("  前 16 位元組: ");
            for (int j = 0; j < 16; j++) {
                printf("%02x ", data[j]);
            }
            printf("\n");
            
            // 解釋為指令
            printf("  指令 (小端序):\n");
            for (int j = 0; j < 16; j += 4) {
                uint32_t inst = (data[j+3] << 24) | (data[j+2] << 16) | (data[j+1] << 8) | data[j];
                printf("    0x%08x\n", inst);
            }
        }
    }
    
    fclose(f);
    return 0;
}
EOF

gcc -o debug_test debug_test.c
./debug_test

echo ""
echo "=== 使用 objdump 檢查指令 ==="
echo ""

# 使用 objdump 檢查前幾條指令
riscv64-unknown-elf-objdump -d ../xv6-riscv/kernel/kernel | head -30

echo ""
echo "=== 檢查模擬器記憶體載入 ==="
echo ""

# 創建一個簡單的測試來檢查模擬器記憶體
cat > test_mem.c << 'EOF'
#include <stdio.h>
#include <stdint.h>

// 簡單的記憶體檢查
int main() {
    // xv6 的前兩條指令應該是:
    // 80000000: 00008117           auipc   sp,0x8
    // 80000004: 86010113           addi    sp,sp,-1952
    
    uint32_t inst1 = 0x00008117;
    uint32_t inst2 = 0x86010113;
    
    printf("預期指令:\n");
    printf("  0x80000000: 0x%08x (auipc sp,0x8)\n", inst1);
    printf("  0x80000004: 0x%08x (addi sp,sp,-1952)\n", inst2);
    
    // 檢查位元組順序
    printf("\n位元組表示 (小端序):\n");
    printf("  inst1: ");
    for (int i = 0; i < 4; i++) {
        printf("%02x ", ((uint8_t*)&inst1)[i]);
    }
    printf("\n");
    
    printf("  inst2: ");
    for (int i = 0; i < 4; i++) {
        printf("%02x ", ((uint8_t*)&inst2)[i]);
    }
    printf("\n");
    
    return 0;
}
EOF

gcc -o test_mem test_mem.c
./test_mem

# 清理
rm -f debug_test.c debug_test test_mem.c test_mem