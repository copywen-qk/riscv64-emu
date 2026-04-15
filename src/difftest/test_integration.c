// DiffTest 整合測試
// 測試 C 模擬器與 Verilog 模型的比對功能

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../cpu/cpu.h"
#include "../memory/memory.h"
#include "../../include/common.h"
#include "../../include/difftest.h"

// 簡單的 DiffTest 測試
void test_difftest_basic(void) {
    printf("=== DiffTest 基本測試 ===\n");
    
    // 初始化 DiffTest
    if (!difftest_init("verilog/rv64_simple_core.v", RAM_BASE, RAM_SIZE)) {
        printf("❌ DiffTest 初始化失敗 (Verilator 可能未安裝)\n");
        printf("   跳過 DiffTest 測試\n");
        return;
    }
    
    printf("✅ DiffTest 初始化成功\n");
    
    // 重置 DiffTest
    difftest_reset();
    printf("✅ DiffTest 重置成功\n");
    
    // 測試簡單指令
    uint64_t test_gpr[32] = {0};
    
    // 測試 1: NOP (addi x0, x0, 0)
    printf("測試 1: NOP 指令... ");
    if (difftest_check(0x80000000, 0x00000013, test_gpr, 0)) {
        printf("✅ 通過\n");
    } else {
        printf("❌ 失敗\n");
    }
    
    // 測試 2: ADDI x1, x0, 42
    printf("測試 2: ADDI 指令... ");
    test_gpr[1] = 42;  // C 模擬器的結果
    if (difftest_check(0x80000004, 0x02a00093, test_gpr, 0)) {
        printf("✅ 通過\n");
    } else {
        printf("❌ 失敗\n");
    }
    
    // 測試 3: ADD x2, x1, x1 (x2 = 84)
    printf("測試 3: ADD 指令... ");
    test_gpr[1] = 42;
    test_gpr[2] = 84;
    if (difftest_check(0x80000008, 0x00108133, test_gpr, 0)) {
        printf("✅ 通過\n");
    } else {
        printf("❌ 失敗\n");
    }
    
    // 顯示統計資訊
    uint64_t total_checks, mismatches;
    difftest_get_stats(&total_checks, &mismatches);
    printf("\n📊 DiffTest 統計:\n");
    printf("   總檢查次數: %lu\n", total_checks);
    printf("   不匹配次數: %lu\n", mismatches);
    printf("   匹配率: %.2f%%\n", 100.0 * (1.0 - (double)mismatches / total_checks));
    
    // 關閉 DiffTest
    difftest_shutdown();
    printf("\n✅ DiffTest 測試完成\n");
}

// 完整的指令序列測試
void test_difftest_sequence(void) {
    printf("\n=== DiffTest 指令序列測試 ===\n");
    
    if (!difftest_is_enabled()) {
        printf("❌ DiffTest 未啟用，跳過測試\n");
        return;
    }
    
    // 測試指令序列
    typedef struct {
        uint64_t pc;
        uint64_t inst;
        const char* desc;
        uint64_t gpr[32];  // 預期結果
    } TestCase;
    
    TestCase test_cases[] = {
        // PC,       指令,        描述,                   暫存器狀態
        {0x80000000, 0x02a00093, "addi x1, x0, 42",     {0, 42}},
        {0x80000004, 0x06400113, "addi x2, x0, 100",    {0, 42, 100}},
        {0x80000008, 0x002081b3, "add x3, x1, x2",      {0, 42, 100, 142}},
        {0x8000000c, 0x12345237, "lui x4, 0x12345",     {0, 42, 100, 142, 0x12345000}},
        {0x80000010, 0x00001297, "auipc x5, 0x1",       {0, 42, 100, 142, 0x12345000, 0x80001000}},
    };
    
    int num_cases = sizeof(test_cases) / sizeof(test_cases[0]);
    int passed = 0;
    
    for (int i = 0; i < num_cases; i++) {
        TestCase *tc = &test_cases[i];
        printf("測試 %d: %s... ", i+1, tc->desc);
        
        if (difftest_check(tc->pc, tc->inst, tc->gpr, 0)) {
            printf("✅ 通過\n");
            passed++;
        } else {
            printf("❌ 失敗\n");
        }
    }
    
    printf("\n📊 測試結果: %d/%d 通過 (%.1f%%)\n", 
           passed, num_cases, 100.0 * passed / num_cases);
}

// 主測試函數
int main(int argc, char *argv[]) {
    (void)argc;  // 未使用參數
    (void)argv;  // 未使用參數
    printf("RISC-V 64 DiffTest 整合測試\n");
    printf("===========================\n\n");
    
    // 檢查 Verilator
    printf("檢查系統環境...\n");
    if (system("which verilator > /dev/null 2>&1") != 0) {
        printf("❌ Verilator 未安裝\n");
        printf("   請安裝 Verilator: sudo apt-get install verilator\n");
        return EXIT_FAILURE;
    }
    printf("✅ Verilator 已安裝\n");
    
    // 運行測試
    test_difftest_basic();
    test_difftest_sequence();
    
    printf("\n=== 所有測試完成 ===\n");
    return EXIT_SUCCESS;
}