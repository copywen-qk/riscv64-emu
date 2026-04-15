# RISC-V 64 擴展指令集測試
# 測試移位、邏輯和比較指令

.section .text
.global _start
_start:
    # 測試移位指令 (Shift Instructions)
    
    # 1. SLLI - 邏輯左移立即數
    li x1, 0x000000000000000F  # 載入測試值
    slli x2, x1, 4             # x2 = x1 << 4 = 0xF0
    # 期望: x2 = 0x00000000000000F0
    
    # 2. SRLI - 邏輯右移立即數
    li x3, 0x00000000000000F0
    srli x4, x3, 4             # x4 = x3 >> 4 = 0x0F
    # 期望: x4 = 0x000000000000000F
    
    # 3. SRAI - 算術右移立即數 (測試符號擴展)
    li x5, 0xFFFFFFFFFFFFFFF0  # -16 的二補數
    srai x6, x5, 4             # x6 = x5 >> 4 = -1
    # 期望: x6 = 0xFFFFFFFFFFFFFFFF
    
    # 4. SLL - 邏輯左移
    li x7, 0x000000000000000F
    li x8, 4
    sll x9, x7, x8             # x9 = x7 << x8 = 0xF0
    # 期望: x9 = 0x00000000000000F0
    
    # 5. SRL - 邏輯右移
    li x10, 0x00000000000000F0
    li x11, 4
    srl x12, x10, x11          # x12 = x10 >> x11 = 0x0F
    # 期望: x12 = 0x000000000000000F
    
    # 6. SRA - 算術右移 (測試符號擴展)
    li x13, 0xFFFFFFFFFFFFFFF0  # -16
    li x14, 4
    sra x15, x13, x14          # x15 = x13 >> x14 = -1
    # 期望: x15 = 0xFFFFFFFFFFFFFFFF
    
    # 測試邏輯指令 (Logical Instructions)
    
    # 7. XORI - 異或立即數
    li x16, 0x00000000000000FF
    xori x17, x16, 0x0F        # x17 = 0xFF ^ 0x0F = 0xF0
    # 期望: x17 = 0x00000000000000F0
    
    # 8. ORI - 或立即數
    li x18, 0x00000000000000F0
    ori x19, x18, 0x0F         # x19 = 0xF0 | 0x0F = 0xFF
    # 期望: x19 = 0x00000000000000FF
    
    # 9. ANDI - 與立即數
    li x20, 0x00000000000000FF
    andi x21, x20, 0xF0        # x21 = 0xFF & 0xF0 = 0xF0
    # 期望: x21 = 0x00000000000000F0
    
    # 10. XOR - 異或
    li x22, 0x00000000000000FF
    li x23, 0x000000000000000F
    xor x24, x22, x23          # x24 = 0xFF ^ 0x0F = 0xF0
    # 期望: x24 = 0x00000000000000F0
    
    # 11. OR - 或
    li x25, 0x00000000000000F0
    li x26, 0x000000000000000F
    or x27, x25, x26           # x27 = 0xF0 | 0x0F = 0xFF
    # 期望: x27 = 0x00000000000000FF
    
    # 12. AND - 與
    li x28, 0x00000000000000FF
    li x29, 0x00000000000000F0
    and x30, x28, x29          # x30 = 0xFF & 0xF0 = 0xF0
    # 期望: x30 = 0x00000000000000F0
    
    # 測試比較指令 (Compare Instructions)
    
    # 13. SLTI - 小於立即數 (有符號)
    li x31, 10
    slti x1, x31, 20           # 10 < 20 = true (1)
    # 期望: x1 = 1
    
    li x2, 20
    slti x3, x2, 10            # 20 < 10 = false (0)
    # 期望: x3 = 0
    
    li x4, -10
    slti x5, x4, 0             # -10 < 0 = true (1)
    # 期望: x5 = 1
    
    # 14. SLTIU - 小於立即數 (無符號)
    li x6, 10
    sltiu x7, x6, 20           # 10 < 20 = true (1)
    # 期望: x7 = 1
    
    li x8, 0xFFFFFFFFFFFFFFFF  # 最大無符號數
    sltiu x9, x8, 0            # 最大數 < 0 = false (0)
    # 期望: x9 = 0
    
    # 15. SLT - 小於 (有符號)
    li x10, 10
    li x11, 20
    slt x12, x10, x11          # 10 < 20 = true (1)
    # 期望: x12 = 1
    
    li x13, 20
    li x14, 10
    slt x15, x13, x14          # 20 < 10 = false (0)
    # 期望: x15 = 0
    
    # 16. SLTU - 小於 (無符號)
    li x16, 10
    li x17, 20
    sltu x18, x16, x17         # 10 < 20 = true (1)
    # 期望: x18 = 1
    
    li x19, 0xFFFFFFFFFFFFFFFF  # 最大無符號數
    li x20, 0
    sltu x21, x19, x20         # 最大數 < 0 = false (0)
    # 期望: x21 = 0
    
    # 測試完成，設置成功標誌
    li x31, 0x12345678  # 成功標誌
    
    # 停止執行
    ebreak