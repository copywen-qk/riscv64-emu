# RISC-V 64 彙編測試程式
# 測試 ecall 和 mret 指令

.section .text
.global _start

_start:
    # 設置 mscratch 為測試值
    li t0, 0x123456789ABCDEF0
    csrw mscratch, t0
    
    # 設置 mtvec (trap 處理程式位址)
    li t1, trap_handler
    csrw mtvec, t1
    
    # 設置 mepc (返回位址)
    li t2, after_ecall
    csrw mepc, t2
    
    # 執行 ecall
    ecall
    
after_ecall:
    # ecall 返回後，檢查 mscratch 是否被修改
    csrr t3, mscratch
    # 如果 t3 == 0xDEADBEEFCAFEBABE，則測試成功
    li t4, 0xDEADBEEFCAFEBABE
    beq t3, t4, test_passed
    
    # 測試失敗
    li a0, 1  # 錯誤碼
    j exit
    
test_passed:
    # 測試成功
    li a0, 0  # 成功碼
    j exit

trap_handler:
    # trap 處理程式
    # 修改 mscratch 為新值
    li t5, 0xDEADBEEFCAFEBABE
    csrw mscratch, t5
    
    # 執行 mret 返回
    mret

exit:
    # 退出程式
    # 簡化：無限循環
    1:
        j 1b