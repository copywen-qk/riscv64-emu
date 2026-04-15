# 基礎指令測試
# 只使用 addi, add, lui, sd, ld, ebreak

.section .text
.global _start
_start:
    # 簡單計算
    addi x1, x0, 42    # x1 = 42
    addi x2, x0, 100   # x2 = 100
    add  x3, x1, x2    # x3 = 142
    
    # 停止執行
    ebreak