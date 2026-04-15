/* 簡單的 RISC-V 64 連結器腳本 */
OUTPUT_ARCH(riscv)
OUTPUT_FORMAT(elf64-littleriscv)
ENTRY(_start)

SECTIONS
{
    /* 從 0x80000000 開始，這是我們的模擬器記憶體基底位址 */
    . = 0x80000000;
    
    .text : {
        *(.text)
    }
    
    .data : {
        *(.data)
    }
    
    .bss : {
        *(.bss)
    }
    
    /* 堆疊指標設置 */
    _stack_start = .;
    . += 0x1000;  /* 4KB 堆疊 */
    _stack_end = .;
    
    /* 結束標記 */
    _end = .;
}