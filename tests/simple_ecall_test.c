// 生成 ecall/mret 測試二進位檔案
// 直接編碼 RISC-V 指令

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

// RISC-V 指令編碼函數
uint32_t encode_i_type(uint8_t opcode, uint8_t rd, uint8_t funct3, uint8_t rs1, int32_t imm) {
    return (imm << 20) | (rs1 << 15) | (funct3 << 12) | (rd << 7) | opcode;
}

uint32_t encode_r_type(uint8_t opcode, uint8_t rd, uint8_t funct3, uint8_t rs1, uint8_t rs2, uint8_t funct7) {
    return (funct7 << 25) | (rs2 << 20) | (rs1 << 15) | (funct3 << 12) | (rd << 7) | opcode;
}

uint32_t encode_csr(uint8_t rd, uint8_t rs1, uint16_t csr, uint8_t funct3) {
    return (csr << 20) | (rs1 << 15) | (funct3 << 12) | (rd << 7) | 0x73; // SYSTEM opcode
}

// 指令定義
#define OPCODE_OP_IMM  0x13
#define OPCODE_SYSTEM  0x73
#define F3_CSRRW      0x1
#define F3_PRIV       0x0

// CSR 位址
#define CSR_MSCRATCH  0x340
#define CSR_MTVEC     0x305
#define CSR_MEPC      0x341

int main() {
    // 創建測試指令序列
    uint32_t instructions[] = {
        // 1. li t0, 0x12345678 (使用 addi)
        encode_i_type(OPCODE_OP_IMM, 5, 0x0, 0, 0x12345678),
        
        // 2. csrrw mscratch, t0
        encode_csr(0, 5, CSR_MSCRATCH, F3_CSRRW),
        
        // 3. li t1, 0x80001000 (trap_handler 位址)
        encode_i_type(OPCODE_OP_IMM, 6, 0x0, 0, 0x1000),
        
        // 4. csrrw mtvec, t1
        encode_csr(0, 6, CSR_MTVEC, F3_CSRRW),
        
        // 5. li t2, 0x80000010 (after_ecall 位址)
        encode_i_type(OPCODE_OP_IMM, 7, 0x0, 0, 0x10),
        
        // 6. csrrw mepc, t2
        encode_csr(0, 7, CSR_MEPC, F3_CSRRW),
        
        // 7. ecall
        encode_i_type(OPCODE_SYSTEM, 0, F3_PRIV, 0, 0x000),
        
        // 8. after_ecall: csrr t3, mscratch
        encode_csr(11, 0, CSR_MSCRATCH, 0x2), // CSRRS with rs1=0
        
        // 9. li t4, 0xDEADBEEF
        encode_i_type(OPCODE_OP_IMM, 12, 0x0, 0, 0xDEADBEEF),
        
        // 10. beq t3, t4, test_passed (簡化: 使用 addi 標記)
        encode_i_type(OPCODE_OP_IMM, 0, 0x0, 0, 0), // nop
        
        // 11. trap_handler: li t5, 0xDEADBEEF
        encode_i_type(OPCODE_OP_IMM, 13, 0x0, 0, 0xDEADBEEF),
        
        // 12. csrrw mscratch, t5
        encode_csr(0, 13, CSR_MSCRATCH, F3_CSRRW),
        
        // 13. mret
        encode_i_type(OPCODE_SYSTEM, 0, F3_PRIV, 0, 0x302),
    };
    
    size_t num_instructions = sizeof(instructions) / sizeof(instructions[0]);
    
    // 寫入二進位檔案
    FILE *fp = fopen("ecall_test.bin", "wb");
    if (!fp) {
        perror("無法開啟檔案");
        return 1;
    }
    
    // 寫入指令
    fwrite(instructions, sizeof(uint32_t), num_instructions, fp);
    fclose(fp);
    
    // 顯示指令內容
    printf("生成的 ecall/mret 測試二進位檔案:\n");
    printf("檔案: ecall_test.bin\n");
    printf("大小: %zu 位元組 (%zu 條指令)\n\n", num_instructions * 4, num_instructions);
    
    printf("指令序列:\n");
    for (size_t i = 0; i < num_instructions; i++) {
        printf("  0x%08x: 0x%08x\n", (unsigned int)(i * 4), instructions[i]);
    }
    
    // 創建簡單的 C 測試程式來載入並執行這個二進位檔案
    printf("\n生成 C 測試程式...\n");
    
    FILE *test_fp = fopen("run_ecall_test.c", "w");
    if (!test_fp) {
        perror("無法建立測試程式");
        return 1;
    }
    
    fprintf(test_fp, "// 自動生成的 ecall/mret 測試程式\n");
    fprintf(test_fp, "#include <stdio.h>\n");
    fprintf(test_fp, "#include <stdlib.h>\n");
    fprintf(test_fp, "#include \"../include/common.h\"\n");
    fprintf(test_fp, "#include \"../src/cpu/cpu.h\"\n");
    fprintf(test_fp, "#include \"../src/memory/memory.h\"\n\n");
    
    fprintf(test_fp, "int main() {\n");
    fprintf(test_fp, "    printf(\"=== ecall/mret 二進位測試 ===\\n\");\n\n");
    
    fprintf(test_fp, "    // 建立 CPU 和記憶體\n");
    fprintf(test_fp, "    CPUState *cpu = cpu_create();\n");
    fprintf(test_fp, "    Memory *mem = memory_create(%lu, 0x80000000);\n", (unsigned long)(128 * 1024 * 1024));
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    if (!cpu || !mem) {\n");
    fprintf(test_fp, "        FATAL(\"Failed to create CPU or memory\");\n");
    fprintf(test_fp, "        return 1;\n");
    fprintf(test_fp, "    }\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    cpu_reset(cpu);\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    // 載入測試程式\n");
    fprintf(test_fp, "    FILE *fp = fopen(\"ecall_test.bin\", \"rb\");\n");
    fprintf(test_fp, "    if (!fp) {\n");
    fprintf(test_fp, "        perror(\"無法開啟 ecall_test.bin\");\n");
    fprintf(test_fp, "        return 1;\n");
    fprintf(test_fp, "    }\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    uint32_t instructions[%zu];\n", num_instructions);
    fprintf(test_fp, "    size_t read = fread(instructions, sizeof(uint32_t), %zu, fp);\n", num_instructions);
    fprintf(test_fp, "    fclose(fp);\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    if (read != %zu) {\n", num_instructions);
    fprintf(test_fp, "        printf(\"讀取指令失敗\\n\");\n");
    fprintf(test_fp, "        return 1;\n");
    fprintf(test_fp, "    }\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    // 寫入記憶體\n");
    fprintf(test_fp, "    for (size_t i = 0; i < %zu; i++) {\n", num_instructions);
    fprintf(test_fp, "        if (paddr_write32(mem, 0x80000000 + i * 4, instructions[i]) != MEM_OK) {\n");
    fprintf(test_fp, "            printf(\"寫入記憶體失敗 at 0x%%08lx\\n\", 0x80000000 + i * 4);\n");
    fprintf(test_fp, "            return 1;\n");
    fprintf(test_fp, "        }\n");
    fprintf(test_fp, "    }\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    printf(\"載入 %%zu 條指令到記憶體\\n\", %zu);\n", num_instructions);
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    // 執行指令\n");
    fprintf(test_fp, "    printf(\"執行指令...\\n\");\n");
    fprintf(test_fp, "    for (int i = 0; i < %zu; i++) {\n", num_instructions);
    fprintf(test_fp, "        if (cpu_execute_one(cpu, mem) < 0) {\n");
    fprintf(test_fp, "            printf(\"指令執行失敗 at PC=0x%%016lx\\n\", cpu->pc);\n");
    fprintf(test_fp, "            break;\n");
    fprintf(test_fp, "        }\n");
    fprintf(test_fp, "    }\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    // 檢查結果\n");
    fprintf(test_fp, "    printf(\"\\n最終狀態:\\n\");\n");
    fprintf(test_fp, "    cpu_dump_registers(cpu);\n");
    fprintf(test_fp, "    printf(\"\\n\");\n");
    fprintf(test_fp, "    cpu_dump_csrs(cpu);\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    // 檢查 mscratch 是否被修改\n");
    fprintf(test_fp, "    uint64_t mscratch = cpu_read_csr(cpu, 0x340);\n");
    fprintf(test_fp, "    printf(\"\\nmscratch = 0x%%016lx\\n\", mscratch);\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    if (mscratch == 0xDEADBEEF) {\n");
    fprintf(test_fp, "        printf(\"✅ ecall/mret 測試成功!\\n\");\n");
    fprintf(test_fp, "    } else {\n");
    fprintf(test_fp, "        printf(\"❌ ecall/mret 測試失敗\\n\");\n");
    fprintf(test_fp, "    }\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    // 清理\n");
    fprintf(test_fp, "    cpu_destroy(cpu);\n");
    fprintf(test_fp, "    memory_destroy(mem);\n");
    fprintf(test_fp, "    \n");
    fprintf(test_fp, "    return 0;\n");
    fprintf(test_fp, "}\n");
    
    fclose(test_fp);
    
    printf("已生成:\n");
    printf("  1. ecall_test.bin - 二進位測試程式\n");
    printf("  2. run_ecall_test.c - C 測試程式\n");
    printf("\n要運行測試，請執行:\n");
    printf("  gcc -std=c11 -Wall -Wextra -Werror -O2 -g -I../include -I../src -o run_ecall_test \\\n");
    printf("      run_ecall_test.c ../src/cpu/cpu.c ../src/memory/memory.c \\\n");
    printf("      ../src/cpu/decode.c ../src/cpu/execute.c -lm\n");
    printf("  ./run_ecall_test\n");
    
    return 0;
}