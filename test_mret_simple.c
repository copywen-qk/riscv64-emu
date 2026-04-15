#include <stdio.h>
#include <stdint.h>

// 簡單的測試程式來理解 mret 指令流程
int main() {
    printf("xv6 start function analysis:\n");
    printf("============================\n");
    printf("\n");
    printf("Start function at 0x8000007c:\n");
    printf("1. Setup stack\n");
    printf("2. Configure mstatus\n");
    printf("3. Set mepc to main address (0x800013d4)\n");
    printf("4. Configure other CSRs (satp, medeleg, mideleg, sie, pmp)\n");
    printf("5. Call timerinit() at 0x80000024\n");
    printf("6. Execute mret to jump to main\n");
    printf("\n");
    printf("Problem: PC becomes 0x0000000080200024 after unknown opcode error\n");
    printf("\n");
    printf("Analysis:\n");
    printf("- 0x80200024 = 0x80000024 + 0x200000\n");
    printf("- This suggests an address calculation error with 0x200000 offset\n");
    printf("- 0x200000 = 2MB, which might be related to memory mapping\n");
    printf("\n");
    printf("Possible issues:\n");
    printf("1. MMU translation error\n");
    printf("2. CSR access error leading to wrong PC\n");
    printf("3. Instruction fetch from wrong address\n");
    printf("\n");
    printf("Next steps:\n");
    printf("1. Check if MMU is enabled (satp register)\n");
    printf("2. Check if timerinit CSR accesses are supported\n");
    printf("3. Add more debugging to trace execution\n");
    
    return 0;
}