#include <stdio.h>
#include <stdint.h>

int32_t extract_imm_j(uint32_t inst) {
    int32_t imm = ((inst >> 21) & 0x3FF) << 1 |
                  ((inst >> 20) & 0x1) << 11 |
                  ((inst >> 12) & 0xFF) << 12 |
                  ((inst >> 31) & 0x1) << 20;
    // 符號擴展
    if (imm & 0x100000) {
        imm |= 0xFFE00000;
    }
    return imm;
}

int main() {
    // 指令: f35ff0ef = jal ra, -0xcc
    uint32_t inst = 0xf35ff0ef;
    
    printf("Testing extract_imm_j function:\n");
    printf("===============================\n");
    printf("Instruction: 0x%08x\n", inst);
    
    // 手動計算
    uint32_t bit31 = (inst >> 31) & 0x1;
    uint32_t bits30_21 = (inst >> 21) & 0x3FF;
    uint32_t bit20 = (inst >> 20) & 0x1;
    uint32_t bits19_12 = (inst >> 12) & 0xFF;
    
    printf("\nField extraction:\n");
    printf("inst[31] = %u (imm[20])\n", bit31);
    printf("inst[30:21] = 0x%03x (imm[10:1])\n", bits30_21);
    printf("inst[20] = %u (imm[11])\n", bit20);
    printf("inst[19:12] = 0x%02x (imm[19:12])\n", bits19_12);
    
    // 計算各部分
    uint32_t part1 = (bits30_21 << 1);      // imm[10:1] << 1
    uint32_t part2 = (bit20 << 11);         // imm[11] << 11
    uint32_t part3 = (bits19_12 << 12);     // imm[19:12] << 12
    uint32_t part4 = (bit31 << 20);         // imm[20] << 20
    
    printf("\nPart calculations:\n");
    printf("part1 (bits30_21 << 1) = 0x%08x\n", part1);
    printf("part2 (bit20 << 11)    = 0x%08x\n", part2);
    printf("part3 (bits19_12 << 12)= 0x%08x\n", part3);
    printf("part4 (bit31 << 20)    = 0x%08x\n", part4);
    
    uint32_t imm_unsigned = part1 | part2 | part3 | part4;
    printf("\nCombined (unsigned): 0x%08x\n", imm_unsigned);
    
    // 符號擴展
    int32_t imm_signed = (int32_t)imm_unsigned;
    if (imm_unsigned & 0x100000) {
        imm_signed |= 0xFFE00000;
    }
    
    printf("After sign extension: 0x%08x (%d)\n", imm_signed, imm_signed);
    
    // 使用函數
    int32_t result = extract_imm_j(inst);
    printf("\nFunction result: 0x%08x (%d)\n", result, result);
    
    // 驗證
    printf("\nVerification:\n");
    printf("Expected: -204 (0xffffff34)\n");
    printf("Got: %d (0x%08x)\n", result, result);
    
    if (result == -204) {
        printf("✓ Correct!\n");
    } else {
        printf("✗ Incorrect!\n");
    }
    
    return 0;
}