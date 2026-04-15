# 簡單的 RV64I 測試程式
# 只使用基礎指令

.section .text
.global _start
_start:
    # 使用 addi 而不是 addiw
    addi x2, x0, 1
    slli x2, x2, 31   # x2 = 0x80000000
    
    # 簡單計算測試
    addi x1, x0, 42    # x1 = 42
    addi x2, x0, 100   # x2 = 100
    add  x3, x1, x2    # x3 = 142
    
    # 記憶體測試
    lui x4, 0x80001    # x4 = 0x80001000
    sd  x3, 0(x4)      # 儲存到記憶體
    ld  x5, 0(x4)      # 讀取回來
    
    # 成功完成
    ebreak