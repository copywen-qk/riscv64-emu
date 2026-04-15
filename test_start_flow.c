#include <stdio.h>
#include <stdint.h>

int main() {
    // 分析 start 函數的指令流
    printf("Start function flow analysis:\n");
    printf("=============================\n");
    
    // 設置 mepc 的指令序列
    printf("1. auipc a5,0x1           # PC = 0x800000ac\n");
    printf("   - 計算: PC + (0x1 << 12) = 0x800000ac + 0x1000 = 0x800010ac\n");
    printf("   - 但實際目標是 main @ 0x800013d4\n");
    printf("\n");
    
    printf("2. addi a5,a5,808        # PC = 0x800000b0\n");
    printf("   - 計算: 0x800010ac + 808 = 0x800010ac + 0x328 = 0x800013d4 ✓\n");
    printf("\n");
    
    printf("3. csrw mepc,a5          # PC = 0x800000b4\n");
    printf("   - 將 0x800013d4 寫入 mepc CSR\n");
    printf("\n");
    
    printf("4. mret                  # PC = 0x80000100\n");
    printf("   - 從 mepc 恢復 PC: PC = 0x800013d4\n");
    printf("   - 應該跳轉到 main 函數\n");
    printf("\n");
    
    printf("問題分析:\n");
    printf("從追蹤輸出看，執行 mret 後 PC 變成了 0x0000000080200024\n");
    printf("這不是 main 的位址 (0x800013d4)\n");
    printf("\n");
    
    printf("可能的原因:\n");
    printf("1. mepc 沒有被正確設置\n");
    printf("2. mret 指令沒有正確執行\n");
    printf("3. 記憶體訪問錯誤導致 PC 被錯誤設置\n");
    printf("\n");
    
    printf("檢查 0x0000000080200024 是什麼:\n");
    printf("- 這可能是未初始化的記憶體區域 (全零)\n");
    printf("- 或者可能是錯誤的位址計算\n");
    
    return 0;
}