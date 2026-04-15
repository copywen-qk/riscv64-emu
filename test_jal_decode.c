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
    
    printf("Instruction: 0x%08x\n", inst);
    printf("Binary: ");
    for (int i = 31; i >= 0; i--) {
        printf("%d", (inst >> i) & 1);
        if (i % 4 == 0) printf(" ");
    }
    printf("\n\n");
    
    printf("Field extraction:\n");
    printf("inst[31] = %d (imm[20])\n", (inst >> 31) & 1);
    printf("inst[30:21] = 0x%03x (imm[10:1])\n", (inst >> 21) & 0x3FF);
    printf("inst[20] = %d (imm[11])\n", (inst >> 20) & 1);
    printf("inst[19:12] = 0x%02x (imm[19:12])\n", (inst >> 12) & 0xFF);
    
    int32_t imm = extract_imm_j(inst);
    printf("\nExtracted immediate: %d (0x%08x)\n", imm, imm);
    
    // 計算目標位址
    uint64_t pc = 0x800000f0;
    uint64_t target = pc + (int64_t)imm;
    
    printf("\nPC = 0x%016lx\n", pc);
    printf("Target = PC + imm = 0x%016lx + %d = 0x%016lx\n", pc, imm, target);
    printf("Expected target: 0x80000024\n");
    
    // 手動計算正確的立即數
    // 從 0x800000f0 到 0x80000024 的偏移是 -0xcc
    printf("\nCorrect offset: -0xcc = -204\n");
    
    return 0;
}