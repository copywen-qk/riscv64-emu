// 簡單的 RISC-V 64 測試程式
// 編譯: riscv64-unknown-elf-gcc -nostdlib -nostartfiles -Ttext=0x80000000 simple_test.c -o simple_test.elf
// 轉換: riscv64-unknown-elf-objcopy -O binary simple_test.elf simple_test.bin

// 簡單的測試程式，測試基本指令
void _start() {
    // 測試 1: ADDI 指令
    // addi x1, x0, 42
    asm volatile(".word 0x02a00093");  // x1 = 42
    
    // 測試 2: ADD 指令  
    // add x2, x1, x1
    asm volatile(".word 0x00108133");  // x2 = x1 + x1 = 84
    
    // 測試 3: LUI 指令
    // lui x3, 0x12345
    asm volatile(".word 0x123452b7");  // x3 = 0x12345000
    
    // 測試 4: AUIPC 指令
    // auipc x4, 0x1000
    asm volatile(".word 0x000102b7");  // x4 = PC + 0x1000
    
    // 測試 5: 記憶體存取
    // 儲存到記憶體
    // sd x1, 0(x0)
    asm volatile(".word 0x00103023");  // mem[0] = x1
    
    // 從記憶體載入
    // ld x5, 0(x0)
    asm volatile(".word 0x00003283");  // x5 = mem[0]
    
    // 測試 6: 條件分支
    // beq x1, x5, label
    asm volatile(".word 0x00508463");  // if x1 == x5, branch
    
    // 如果不相等，設定錯誤標誌
    // addi x6, x0, 1  (錯誤)
    asm volatile(".word 0x00100313");
    
    // 標籤位置
    // addi x6, x0, 0  (成功)
    asm volatile(".word 0x00000313");
    
    // 測試 7: 無條件跳躍
    // jal x7, end
    asm volatile(".word 0x008003ef");
    
    // 這裡不應該執行
    // addi x8, x0, 1  (錯誤)
    asm volatile(".word 0x00100413");
    
    // 結束標籤
    // 無限循環
    asm volatile("1: j 1b");
    asm volatile(".word 0x0000006f");
}