// RISC-V 64 模擬器演示測試
// 編譯: gcc -o demo_test demo_test.c
// 執行: ./demo_test

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

// 簡單的指令編碼函數
uint32_t encode_addi(uint8_t rd, uint8_t rs1, int32_t imm) {
    // addi rd, rs1, imm
    return ((imm & 0xFFF) << 20) | (rs1 << 15) | (0 << 12) | (rd << 7) | 0x13;
}

uint32_t encode_add(uint8_t rd, uint8_t rs1, uint8_t rs2) {
    // add rd, rs1, rs2
    return (0 << 25) | (rs2 << 20) | (rs1 << 15) | (0 << 12) | (rd << 7) | 0x33;
}

uint32_t encode_lui(uint8_t rd, int32_t imm) {
    // lui rd, imm
    return (imm & 0xFFFFF000) | (rd << 7) | 0x37;
}

uint32_t encode_auipc(uint8_t rd, int32_t imm) {
    // auipc rd, imm
    return (imm & 0xFFFFF000) | (rd << 7) | 0x17;
}

uint32_t encode_jal(uint8_t rd, int32_t imm) {
    // jal rd, imm
    // J-type: imm[20|10:1|11|19:12]
    uint32_t imm20 = (imm >> 20) & 0x1;
    uint32_t imm10_1 = (imm >> 1) & 0x3FF;
    uint32_t imm11 = (imm >> 11) & 0x1;
    uint32_t imm19_12 = (imm >> 12) & 0xFF;
    
    uint32_t encoded = (imm20 << 31) | (imm10_1 << 21) | (imm11 << 20) | (imm19_12 << 12);
    return encoded | (rd << 7) | 0x6F;
}

int main() {
    printf("=== RISC-V 64 模擬器演示測試 ===\n\n");
    
    // 測試指令序列
    printf("測試指令序列:\n");
    printf("1. addi x1, x0, 42      // x1 = 42\n");
    printf("2. addi x2, x0, 100     // x2 = 100\n");
    printf("3. add x3, x1, x2       // x3 = x1 + x2 = 142\n");
    printf("4. lui x4, 0x12345      // x4 = 0x12345000\n");
    printf("5. auipc x5, 0x1000     // x5 = PC + 0x1000\n");
    printf("6. jal x6, +16          // 跳躍到指令 10\n");
    printf("7. addi x7, x0, 1       // 不應該執行\n");
    printf("8. addi x7, x0, 0       // x7 = 0 (成功標誌)\n");
    printf("9. ebreak               // 停止執行\n\n");
    
    // 編碼指令
    uint32_t instructions[] = {
        encode_addi(1, 0, 42),      // x1 = 42
        encode_addi(2, 0, 100),     // x2 = 100
        encode_add(3, 1, 2),        // x3 = x1 + x2
        encode_lui(4, 0x12345000),  // x4 = 0x12345000
        encode_auipc(5, 0x1000),    // x5 = PC + 0x1000
        encode_jal(6, 16),          // 跳躍到指令 10 (PC + 16)
        0x00100393,                 // addi x7, x0, 1 (不應該執行)
        0x00000393,                 // addi x7, x0, 0 (成功標誌)
        0x00100073,                 // ebreak
    };
    
    size_t count = sizeof(instructions) / sizeof(instructions[0]);
    
    printf("編碼後的指令 (十六進位):\n");
    for (size_t i = 0; i < count; i++) {
        printf("  0x%08lx: 0x%08x\n", 0x80000000 + i * 4, instructions[i]);
    }
    
    printf("\n預期執行結果:\n");
    printf("  x1 = 42\n");
    printf("  x2 = 100\n");
    printf("  x3 = 142\n");
    printf("  x4 = 0x12345000\n");
    printf("  x5 = PC + 0x1000 (約 0x80001000)\n");
    printf("  x6 = 返回位址 (PC + 4)\n");
    printf("  x7 = 0 (成功標誌)\n");
    
    printf("\n如何使用模擬器測試:\n");
    printf("1. 生成二進位檔案:\n");
    printf("   cd /home/openclaw/.openclaw/workspace/riscv64-emu\n");
    printf("   gcc -o tests/gen_test tests/test_binary.c && ./tests/gen_test\n");
    printf("\n2. 載入並執行:\n");
    printf("   ./riscv64-emu -f test.bin -i 10 --dump-regs\n");
    printf("\n3. 或使用內建測試:\n");
    printf("   ./riscv64-emu --test\n");
    
    return 0;
}