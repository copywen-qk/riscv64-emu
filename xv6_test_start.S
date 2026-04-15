# xv6-riscv 風格啟動程式碼
# 參考: https://github.com/mit-pdos/xv6-riscv

#include "riscv.h"

.section .text
.global _entry
_entry:
    # 設置堆疊指標 (sp)
    # xv6 使用 0x80000000 作為初始堆疊頂部
    li sp, 0x80000000
    
    # 清除 BSS 段
    la a0, _bss_start
    la a1, _bss_end
    bgeu a0, a1, 2f
1:
    sd zero, (a0)
    addi a0, a0, 8
    bltu a0, a1, 1b
2:
    
    # 呼叫 main 函數
    # 按照 xv6 啟動約定:
    # a0 = hart ID (0)
    # a1 = DTB 位址 (由模擬器提供)
    call main
    
    # 如果 main 返回，進入無限循環
1:
    j 1b

.section .bss
.align 4
_bss_start:
    .skip 4096  # 4KB BSS
_bss_end:

.section .data
.align 4
hello_msg:
    .asciz "Hello from xv6 test!\n"

.section .text
.global main
main:
    # 函數序言
    addi sp, sp, -16
    sd ra, 8(sp)
    sd fp, 0(sp)
    addi fp, sp, 16
    
    # 列印歡迎訊息
    la a0, hello_msg
    call printf
    
    # 簡單計算測試
    li a0, 42
    li a1, 100
    add a2, a0, a1  # a2 = 142
    
    # 列印結果
    mv a0, a2
    call print_num
    
    # 函數結尾
    ld ra, 8(sp)
    ld fp, 0(sp)
    addi sp, sp, 16
    ret

# 簡單的 printf 函數 (簡化版)
printf:
    # 這裡簡化為直接呼叫 UART 輸出
    # 實際 xv6 會使用 console 驅動
    ret

# 簡單的數字列印函數
print_num:
    # 簡化實現
    ret
