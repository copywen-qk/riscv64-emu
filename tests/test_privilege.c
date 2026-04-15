// 特權模式測試程式
// 測試 ecall, mret, CSR 操作

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/common.h"
#include "../src/cpu/cpu.h"
#include "../src/memory/memory.h"

// 簡單的測試：寫入 CSR，執行 ecall，然後 mret 返回
void test_privilege_basic(void) {
    printf("=== 基本特權模式測試 ===\n");
    
    CPUState *cpu = cpu_create();
    Memory *mem = memory_create(RAM_SIZE, RAM_BASE);
    
    if (!cpu || !mem) {
        FATAL("Failed to create CPU or memory");
        return;
    }
    
    cpu_reset(cpu);
    
    // 設置初始狀態
    printf("1. 設置初始 CSR 值:\n");
    
    // 設置 mtvec (trap 處理程式位址)
    cpu_write_csr(cpu, CSR_MTVEC, 0x80001000);
    printf("   mtvec = 0x%016lx\n", cpu_read_csr(cpu, CSR_MTVEC));
    
    // 設置 mscratch (暫存空間)
    cpu_write_csr(cpu, CSR_MSCRATCH, 0xDEADBEEFCAFEBABE);
    printf("   mscratch = 0x%016lx\n", cpu_read_csr(cpu, CSR_MSCRATCH));
    
    // 設置 mepc (返回位址)
    cpu_write_csr(cpu, CSR_MEPC, 0x80000004);
    printf("   mepc = 0x%016lx\n", cpu_read_csr(cpu, CSR_MEPC));
    
    // 檢查當前特權等級
    printf("2. 當前特權等級: %d (3 = M-mode)\n", cpu->priv_level);
    
    // 執行 ecall
    printf("3. 執行 ecall:\n");
    cpu_execute_ecall(cpu);
    
    printf("   ecall 後狀態:\n");
    printf("     PC = 0x%016lx (應該跳轉到 mtvec)\n", cpu->pc);
    printf("     mcause = 0x%016lx (應該為 11 = M-mode ecall)\n", cpu_read_csr(cpu, CSR_MCAUSE));
    printf("     mepc = 0x%016lx (應該保存原 PC)\n", cpu_read_csr(cpu, CSR_MEPC));
    
    // 驗證 ecall 處理
    if (cpu->pc == 0x80001000 && 
        cpu_read_csr(cpu, CSR_MCAUSE) == 11 &&
        cpu_read_csr(cpu, CSR_MEPC) == 0x80000000) {
        printf("   ✅ ecall 處理正確\n");
    } else {
        printf("   ❌ ecall 處理錯誤\n");
    }
    
    // 執行 mret 返回
    printf("4. 執行 mret 返回:\n");
    cpu_execute_mret(cpu);
    
    printf("   mret 後狀態:\n");
    printf("     PC = 0x%016lx (應該返回 mepc)\n", cpu->pc);
    printf("     特權等級: %d (應該為 M-mode)\n", cpu->priv_level);
    
    // 驗證 mret 處理
    if (cpu->pc == 0x80000000 && cpu->priv_level == PRIV_M) {
        printf("   ✅ mret 處理正確\n");
    } else {
        printf("   ❌ mret 處理錯誤\n");
    }
    
    // 測試 CSR 系統指令
    printf("5. 測試 CSR 系統指令:\n");
    
    // 測試 csrrw
    u64 old_value = cpu_csrrw(cpu, CSR_MSCRATCH, 0x123456789ABCDEF0);
    u64 new_value = cpu_read_csr(cpu, CSR_MSCRATCH);
    printf("   csrrw: old=0x%016lx, new=0x%016lx\n", old_value, new_value);
    
    if (old_value == 0xDEADBEEFCAFEBABE && new_value == 0x123456789ABCDEF0) {
        printf("   ✅ csrrw 正確\n");
    } else {
        printf("   ❌ csrrw 錯誤\n");
    }
    
    // 測試 csrrs
    cpu_write_csr(cpu, CSR_MSCRATCH, 0x00000000000000FF);
    old_value = cpu_csrrs(cpu, CSR_MSCRATCH, 0x00000000000000F0);
    new_value = cpu_read_csr(cpu, CSR_MSCRATCH);
    printf("   csrrs: old=0x%016lx, new=0x%016lx\n", old_value, new_value);
    
    // 測試 csrrc
    cpu_write_csr(cpu, CSR_MSCRATCH, 0x00000000000000FF);
    old_value = cpu_csrrc(cpu, CSR_MSCRATCH, 0x000000000000000F);
    new_value = cpu_read_csr(cpu, CSR_MSCRATCH);
    printf("   csrrc: old=0x%016lx, new=0x%016lx\n", old_value, new_value);
    
    // 傾印 CSR 狀態
    printf("\n6. 最終 CSR 狀態:\n");
    cpu_dump_csrs(cpu);
    
    // 清理
    cpu_destroy(cpu);
    memory_destroy(mem);
    
    printf("\n✅ 基本特權模式測試完成\n");
}

// 測試中斷處理
void test_interrupt_handling(void) {
    printf("\n=== 中斷處理測試 ===\n");
    
    CPUState *cpu = cpu_create();
    if (!cpu) {
        FATAL("Failed to create CPU");
        return;
    }
    
    cpu_reset(cpu);
    
    // 設置 mtvec
    cpu_write_csr(cpu, CSR_MTVEC, 0x80002000);
    
    // 啟用中斷
    cpu->interrupts_enabled = true;
    
    // 請求軟體中斷
    printf("1. 請求軟體中斷...\n");
    cpu_request_interrupt(cpu, INT_SOFTWARE_M);
    
    printf("   待處理中斷: 0x%016lx\n", cpu->pending_interrupts);
    printf("   中斷啟用: %s\n", cpu->interrupts_enabled ? "是" : "否");
    
    // 處理中斷
    printf("2. 處理中斷...\n");
    cpu_handle_interrupts(cpu);
    
    printf("   中斷後狀態:\n");
    printf("     PC = 0x%016lx (應該跳轉到 mtvec)\n", cpu->pc);
    printf("     mcause = 0x%016lx (應該為 0x80000003 = M-mode 軟體中斷)\n", cpu_read_csr(cpu, CSR_MCAUSE));
    
    if (cpu->pc == 0x80002000 && 
        cpu_read_csr(cpu, CSR_MCAUSE) == 0x80000003) {
        printf("   ✅ 中斷處理正確\n");
    } else {
        printf("   ❌ 中斷處理錯誤\n");
    }
    
    cpu_destroy(cpu);
    printf("\n✅ 中斷處理測試完成\n");
}

// 測試例外處理
void test_exception_handling(void) {
    printf("\n=== 例外處理測試 ===\n");
    
    CPUState *cpu = cpu_create();
    if (!cpu) {
        FATAL("Failed to create CPU");
        return;
    }
    
    cpu_reset(cpu);
    
    // 設置 mtvec
    cpu_write_csr(cpu, CSR_MTVEC, 0x80003000);
    
    // 引發非法指令例外
    printf("1. 引發非法指令例外...\n");
    cpu_raise_exception(cpu, EXC_ILLEGAL_INST, 0x12345678);
    
    printf("   例外後狀態:\n");
    printf("     PC = 0x%016lx (應該跳轉到 mtvec)\n", cpu->pc);
    printf("     mcause = 0x%016lx (應該為 2 = 非法指令)\n", cpu_read_csr(cpu, CSR_MCAUSE));
    printf("     mtval = 0x%016lx (應該為 0x12345678)\n", cpu_read_csr(cpu, CSR_MTVAL));
    
    if (cpu->pc == 0x80003000 && 
        cpu_read_csr(cpu, CSR_MCAUSE) == 2 &&
        cpu_read_csr(cpu, CSR_MTVAL) == 0x12345678) {
        printf("   ✅ 例外處理正確\n");
    } else {
        printf("   ❌ 例外處理錯誤\n");
    }
    
    // 測試 ebreak
    printf("\n2. 測試 ebreak 指令...\n");
    cpu->pc = 0x80000010;  // 設置新的 PC
    cpu_execute_ebreak(cpu);
    
    printf("   ebreak 後狀態:\n");
    printf("     PC = 0x%016lx (應該跳轉到 mtvec)\n", cpu->pc);
    printf("     mcause = 0x%016lx (應該為 3 = breakpoint)\n", cpu_read_csr(cpu, CSR_MCAUSE));
    printf("     mtval = 0x%016lx (應該為 0x80000010)\n", cpu_read_csr(cpu, CSR_MTVAL));
    
    cpu_destroy(cpu);
    printf("\n✅ 例外處理測試完成\n");
}

// 全域日誌等級
LogLevel g_log_level = LOG_INFO;

// 主測試函數
int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;
    
    printf("RISC-V 64 特權模式與 CSR 測試\n");
    printf("===============================\n\n");
    
    // 設置日誌等級
    g_log_level = LOG_INFO;
    
    // 運行所有測試
    test_privilege_basic();
    test_interrupt_handling();
    test_exception_handling();
    
    printf("\n=== 所有特權模式測試完成 ===\n");
    return EXIT_SUCCESS;
}