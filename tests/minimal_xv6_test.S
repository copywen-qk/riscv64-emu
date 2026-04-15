# 最小 xv6 測試程式
# 不使用外部標頭檔案

.section .text
.global _start
_start:
    # 設置堆疊指標
    li sp, 0x80000000
    
    # 簡單的指令測試
    li x1, 42        # x1 = 42
    li x2, 100       # x2 = 100
    add x3, x1, x2   # x3 = 142
    
    # 寫入記憶體測試
    li x4, 0x80001000
    sd x3, 0(x4)     # 儲存結果到記憶體
    
    # 讀取記憶體測試
    ld x5, 0(x4)     # x5 應該等於 142
    
    # CSR 測試
    csrrw x0, mscratch, x3  # 寫入 mscratch
    
    # 成功完成
    li x6, 0x123456789abcdef0
    ebreak           # 停止執行

.section .data
.align 8
test_data:
    .dword 0xdeadbeefcafebabe
    .dword 0x1234567890abcdef

.section .bss
.align 8
bss_area:
    .skip 1024