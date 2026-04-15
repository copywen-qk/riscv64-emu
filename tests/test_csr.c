// CSR 和特權指令測試
// 測試 ecall, mret, csrrw, csrrs, csrrc 等指令

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/common.h"
#include "../src/cpu/cpu.h"
#include "../src/memory/memory.h"

// 測試 CSR 讀寫
void test_csr_read_write(void) {
    printf("=== CSR 讀寫測試 ===\n");
    
    CPUState *cpu = cpu_create();
    if (!cpu) {
        FATAL("Failed to create CPU");
        return;
    }
    
    cpu_reset(cpu);
    
    // 測試 1: 寫入 CSR
    printf("測試 1: 寫入 mscratch... ");
    cpu_write_csr(cpu, CSR_MSCRATCH, 0x123456789ABCDEF0);
    u64 value = cpu_read_csr(cpu, CSR_MSCRATCH);
    if (value == 0x123456789ABCDEF0) {
        printf("✅ 通過 (mscratch=0x%016lx)\n", value);
    } else {
        printf("❌ 失敗 (期望: 0x123456789ABCDEF0, 實際: 0x%016lx)\n", value);
    }
    
    // 測試 2: 寫入 mtvec
    printf("測試 2: 寫入 mtvec... ");
    cpu_write_csr(cpu, CSR_MTVEC, 0x80001000);
    value = cpu_read_csr(cpu, CSR_MTVEC);
    if (value == 0x80001000) {
        printf("✅ 通過 (mtvec=0x%016lx)\n", value);
    } else {
        printf("❌ 失敗 (期望: 0x80001000, 實際: 0x%016lx)\n", value);
    }
    
    // 測試 3: 寫入 mepc
    printf("測試 3: 寫入 mepc... ");
    cpu_write_csr(cpu, CSR_MEPC, 0x80002000);
    value = cpu_read_csr(cpu, CSR_MEPC);
    if (value == 0x80002000) {
        printf("✅ 通過 (mepc=0x%016lx)\n", value);
    } else {
        printf("❌ 失敗 (期望: 0x80002000, 實際: 0x%016lx)\n", value);
    }
    
    // 測試 4: 寫入 mcause
    printf("測試 4: 寫入 mcause... ");
    cpu_write_csr(cpu, CSR_MCAUSE, 0x8000000B);  // 機器模式外部中斷
    value = cpu_read_csr(cpu, CSR_MCAUSE);
    if (value == 0x8000000B) {
        printf("✅ 通過 (mcause=0x%016lx)\n", value);
    } else {
        printf("❌ 失敗 (期望: 0x8000000B, 實際: 0x%016lx)\n", value);
    }
    
    // 顯示 CSR 狀態
    printf("\nCSR 狀態:\n");
    cpu_dump_csrs(cpu);
    
    cpu_destroy(cpu);
    printf("\n✅ CSR 讀寫測試完成\n");
}

// 測試 CSR 系統指令 (csrrw, csrrs, csrrc)
void test_csr_instructions(void) {
    printf("\n=== CSR 系統指令測試 ===\n");
    
    CPUState *cpu = cpu_create();
    if (!cpu) {
        FATAL("Failed to create CPU");
        return;
    }
    
    cpu_reset(cpu);
    
    // 初始化測試值
    cpu_write_csr(cpu, CSR_MSCRATCH, 0x00000000F0F0F0F0);
    
    // 測試 csrrw: 讀取舊值，寫入新值
    printf("測試 1: csrrw 指令... ");
    u64 old_value = cpu_csrrw(cpu, CSR_MSCRATCH, 0x123456789ABCDEF0);
    u64 new_value = cpu_read_csr(cpu, CSR_MSCRATCH);
    
    if (old_value == 0x00000000F0F0F0F0 && new_value == 0x123456789ABCDEF0) {
        printf("✅ 通過 (old=0x%016lx, new=0x%016lx)\n", old_value, new_value);
    } else {
        printf("❌ 失敗 (old期望: 0xF0F0F0F0, 實際: 0x%016lx, new期望: 0x123456789ABCDEF0, 實際: 0x%016lx)\n", 
               old_value, new_value);
    }
    
    // 測試 csrrs: 讀取舊值，設置位元
    printf("測試 2: csrrs 指令... ");
    cpu_write_csr(cpu, CSR_MSCRATCH, 0x00000000000000FF);
    old_value = cpu_csrrs(cpu, CSR_MSCRATCH, 0x00000000000000F0);
    new_value = cpu_read_csr(cpu, CSR_MSCRATCH);
    
    if (old_value == 0x00000000000000FF && new_value == 0x00000000000000FF) {
        printf("✅ 通過 (old=0x%016lx, new=0x%016lx)\n", old_value, new_value);
    } else {
        printf("❌ 失敗\n");
    }
    
    // 測試 csrrc: 讀取舊值，清除位元
    printf("測試 3: csrrc 指令... ");
    cpu_write_csr(cpu, CSR_MSCRATCH, 0x00000000000000FF);
    old_value = cpu_csrrc(cpu, CSR_MSCRATCH, 0x000000000000000F);
    new_value = cpu_read_csr(cpu, CSR_MSCRATCH);
    
    if (old_value == 0x00000000000000FF && new_value == 0x00000000000000F0) {
        printf("✅ 通過 (old=0x%016lx, new=0x%016lx)\n", old_value, new_value);
    } else {
        printf("❌ 失敗\n");
    }
    
    cpu_destroy(cpu);
    printf("\n✅ CSR 系統指令測試完成\n");
}

// 測試特權指令 (ecall, mret)
void test_privilege_instructions(void) {
    printf("\n=== 特權指令測試 ===\n");
    
    CPUState *cpu = cpu_create();
    if (!cpu) {
        FATAL("Failed to create CPU");
        return;
    }
    
    cpu_reset(cpu);
    
    // 設置初始狀態
    cpu->pc = 0x80000000;
    cpu_write_csr(cpu, CSR_MTVEC, 0x80001000);  // trap 處理程式位址
    cpu_write_csr(cpu, CSR_MEPC, 0x80000004);   // 返回位址
    
    printf("初始狀態:\n");
    printf("  PC: 0x%016lx\n", cpu->pc);
    printf("  mtvec: 0x%016lx\n", cpu_read_csr(cpu, CSR_MTVEC));
    printf("  mepc: 0x%016lx\n", cpu_read_csr(cpu, CSR_MEPC));
    printf("  特權等級: %d\n", cpu->priv_level);
    
    // 測試 ecall
    printf("\n測試 1: 執行 ecall...\n");
    cpu_execute_ecall(cpu);
    
    printf("  ecall 後狀態:\n");
    printf("    PC: 0x%016lx (應該跳轉到 mtvec)\n", cpu->pc);
    printf("    mcause: 0x%016lx (應該為 11 = M-mode ecall)\n", cpu_read_csr(cpu, CSR_MCAUSE));
    printf("    mepc: 0x%016lx (應該保存原 PC)\n", cpu_read_csr(cpu, CSR_MEPC));
    
    if (cpu->pc == 0x80001000 && 
        cpu_read_csr(cpu, CSR_MCAUSE) == 11 &&
        cpu_read_csr(cpu, CSR_MEPC) == 0x80000000) {
        printf("  ✅ ecall 處理正確\n");
    } else {
        printf("  ❌ ecall 處理錯誤\n");
    }
    
    // 測試 mret
    printf("\n測試 2: 執行 mret...\n");
    cpu_execute_mret(cpu);
    
    printf("  mret 後狀態:\n");
    printf("    PC: 0x%016lx (應該返回 mepc)\n", cpu->pc);
    printf("    特權等級: %d (應該為 M-mode)\n", cpu->priv_level);
    
    if (cpu->pc == 0x80000000 && cpu->priv_level == PRIV_M) {
        printf("  ✅ mret 處理正確\n");
    } else {
        printf("  ❌ mret 處理錯誤\n");
    }
    
    // 測試 ebreak
    printf("\n測試 3: 執行 ebreak...\n");
    cpu->pc = 0x80000008;  // 設置新的 PC
    cpu_execute_ebreak(cpu);
    
    printf("  ebreak 後狀態:\n");
    printf("    PC: 0x%016lx (應該跳轉到 mtvec)\n", cpu->pc);
    printf("    mcause: 0x%016lx (應該為 3 = breakpoint)\n", cpu_read_csr(cpu, CSR_MCAUSE));
    
    if (cpu->pc == 0x80001000 && cpu_read_csr(cpu, CSR_MCAUSE) == 3) {
        printf("  ✅ ebreak 處理正確\n");
    } else {
        printf("  ❌ ebreak 處理錯誤\n");
    }
    
    cpu_destroy(cpu);
    printf("\n✅ 特權指令測試完成\n");
}

// 整合測試：模擬 ecall -> trap 處理 -> mret 返回
void test_ecall_mret_cycle(void) {
    printf("\n=== ecall/mret 循環測試 ===\n");
    
    CPUState *cpu = cpu_create();
    if (!cpu) {
        FATAL("Failed to create CPU");
        return;
    }
    
    cpu_reset(cpu);
    
    // 設置 trap 處理程式
    cpu_write_csr(cpu, CSR_MTVEC, 0x80001000);
    
    // 模擬使用者程式
    printf("步驟 1: 使用者程式在 0x80000000 執行\n");
    cpu->pc = 0x80000000;
    printf("  PC: 0x%016lx\n", cpu->pc);
    printf("  特權等級: %d (M-mode)\n", cpu->priv_level);
    
    // 執行 ecall
    printf("\n步驟 2: 執行 ecall\n");
    cpu_execute_ecall(cpu);
    
    printf("  進入 trap 處理程式:\n");
    printf("    PC: 0x%016lx (mtvec)\n", cpu->pc);
    printf("    mcause: 0x%016lx\n", cpu_read_csr(cpu, CSR_MCAUSE));
    printf("    mepc: 0x%016lx (返回位址)\n", cpu_read_csr(cpu, CSR_MEPC));
    
    // 模擬 trap 處理程式執行
    printf("\n步驟 3: trap 處理程式執行 (在 0x80001000)\n");
    cpu->pc = 0x80001000;
    
    // 執行 mret 返回
    printf("\n步驟 4: 執行 mret 返回使用者程式\n");
    cpu_execute_mret(cpu);
    
    printf("  返回使用者程式:\n");
    printf("    PC: 0x%016lx (mepc)\n", cpu->pc);
    printf("    特權等級: %d (M-mode)\n", cpu->priv_level);
    
    // 驗證
    if (cpu->pc == 0x80000000 && 
        cpu_read_csr(cpu, CSR_MEPC) == 0x80000000 &&
        cpu->priv_level == PRIV_M) {
        printf("\n✅ ecall/mret 循環測試成功\n");
    } else {
        printf("\n❌ ecall/mret 循環測試失敗\n");
    }
    
    cpu_destroy(cpu);
}

// 主測試函數
int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;
    
    printf("RISC-V 64 CSR 和特權指令測試\n");
    printf("=============================\n\n");
    
    // 運行所有測試
    test_csr_read_write();
    test_csr_instructions();
    test_privilege_instructions();
    test_ecall_mret_cycle();
    
    printf("\n=== 所有測試完成 ===\n");
    return EXIT_SUCCESS;
}