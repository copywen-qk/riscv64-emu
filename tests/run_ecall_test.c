// 自動生成的 ecall/mret 測試程式
#include <stdio.h>
#include <stdlib.h>
#include "../include/common.h"
#include "../src/cpu/cpu.h"
#include "../src/memory/memory.h"

// 全域日誌等級
LogLevel g_log_level = LOG_INFO;

int main() {
    printf("=== ecall/mret 二進位測試 ===\n");

    // 建立 CPU 和記憶體
    CPUState *cpu = cpu_create();
    Memory *mem = memory_create(134217728, 0x80000000);
    
    if (!cpu || !mem) {
        FATAL("Failed to create CPU or memory");
        return 1;
    }
    
    cpu_reset(cpu);
    
    // 載入測試程式
    FILE *fp = fopen("ecall_test.bin", "rb");
    if (!fp) {
        perror("無法開啟 ecall_test.bin");
        return 1;
    }
    
    uint32_t instructions[13];
    size_t read = fread(instructions, sizeof(uint32_t), 13, fp);
    fclose(fp);
    
    if (read != 13) {
        printf("讀取指令失敗\n");
        return 1;
    }
    
    // 寫入記憶體
    for (size_t i = 0; i < 13; i++) {
        if (paddr_write32(mem, 0x80000000 + i * 4, instructions[i]) != MEM_OK) {
            printf("寫入記憶體失敗 at 0x%08lx\n", 0x80000000 + i * 4);
            return 1;
        }
    }
    
    printf("載入 %d 條指令到記憶體\n", 13);
    
    // 執行指令
    printf("執行指令...\n");
    for (int i = 0; i < 13; i++) {
        if (cpu_execute_one(cpu, mem) < 0) {
            printf("指令執行失敗 at PC=0x%016lx\n", cpu->pc);
            break;
        }
    }
    
    // 檢查結果
    printf("\n最終狀態:\n");
    cpu_dump_registers(cpu);
    printf("\n");
    cpu_dump_csrs(cpu);
    
    // 檢查 mscratch 是否被修改
    uint64_t mscratch = cpu_read_csr(cpu, 0x340);
    printf("\nmscratch = 0x%016lx\n", mscratch);
    
    if (mscratch == 0xDEADBEEF) {
        printf("✅ ecall/mret 測試成功!\n");
    } else {
        printf("❌ ecall/mret 測試失敗\n");
    }
    
    // 清理
    cpu_destroy(cpu);
    memory_destroy(mem);
    
    return 0;
}
