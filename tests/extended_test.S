# 擴展指令測試
# 測試新實作的指令

.section .text
.global _start
_start:
    # 測試 SLTI
    addi x1, x0, 10      # x1 = 10
    slti x2, x1, 20      # x2 = 1 (10 < 20)
    slti x3, x1, 5       # x3 = 0 (10 >= 5)
    
    # 測試 SLTIU
    addi x4, x0, -1      # x4 = 0xFFFFFFFFFFFFFFFF
    sltiu x5, x4, 1      # x5 = 0 (很大的無符號數 >= 1)
    
    # 測試 XORI/ORI/ANDI
    addi x6, x0, 0x0F    # x6 = 0x0F
    xori x7, x6, 0x33    # x7 = 0x0F ^ 0x33 = 0x3C
    ori  x8, x6, 0x33    # x8 = 0x0F | 0x33 = 0x3F
    andi x9, x6, 0x33    # x9 = 0x0F & 0x33 = 0x03
    
    # 測試移位指令
    addi x10, x0, 0x123  # x10 = 0x123
    slli x11, x10, 4     # x11 = 0x1230
    srli x12, x10, 4     # x12 = 0x12
    addi x13, x0, -8     # x13 = -8 (0xFFFFFFFFFFFFFFF8)
    srai x14, x13, 2     # x14 = -2 (0xFFFFFFFFFFFFFFFE)
    
    # 測試暫存器運算
    addi x15, x0, 7      # x15 = 7
    addi x16, x0, 3      # x16 = 3
    sll  x17, x15, x16   # x17 = 7 << 3 = 56
    srl  x18, x15, x16   # x18 = 7 >> 3 = 0
    sra  x19, x13, x16   # x19 = -8 >> 3 = -1
    
    # 測試比較指令
    slt  x20, x15, x16   # x20 = 0 (7 >= 3)
    slt  x21, x16, x15   # x21 = 1 (3 < 7)
    sltu x22, x15, x16   # x22 = 0 (7 >= 3)
    
    # 測試邏輯指令
    xor  x23, x15, x16   # x23 = 7 ^ 3 = 4
    or   x24, x15, x16   # x24 = 7 | 3 = 7
    and  x25, x15, x16   # x25 = 7 & 3 = 3
    
    # 成功完成
    ebreak