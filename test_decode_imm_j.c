#include <stdio.h>
#include <stdint.h>

// 從 decode.c 複製的函數
typedef int32_t i32;
typedef uint32_t u32;

i32 extract_imm_j(u32 inst) {
    i32 imm = ((inst >> 21) & 0x3FF) << 1 |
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
    // 測試多個指令
    uint32_t test_insts[] = {
        0xf35ff0ef,  // jal ra, -0xcc (從 0x800000f0 到 0x80000024)
        0x000000ef,  // jal ra, 0 (nop)
        0xfffff06f,  // jal zero, -0x10
    };
    
    const char *test_names[] = {
        "jal ra, -0xcc",
        "jal ra, 0 (nop)",
        "jal zero, -0x10",
    };
    
    printf("Testing extract_imm_j from decode.c:\n");
    printf("====================================\n\n");
    
    for (int i = 0; i < 3; i++) {
        uint32_t inst = test_insts[i];
        i32 imm = extract_imm_j(inst);
        
        printf("Test %d: %s\n", i+1, test_names[i]);
        printf("  Instruction: 0x%08x\n", inst);
        printf("  Extracted imm: %d (0x%08x)\n", imm, imm);
        
        // 計算目標位址（假設 PC 是 0x800000f0）
        if (i == 0) {
            uint64_t pc = 0x800000f0;
            uint64_t target = pc + (int64_t)imm;
            printf("  PC=0x%016lx, target=0x%016lx\n", pc, target);
            printf("  Expected: 0x80000024\n");
        }
        
        printf("\n");
    }
    
    return 0;
}