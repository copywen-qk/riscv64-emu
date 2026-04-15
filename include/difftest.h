#ifndef DIFFTEST_WRAPPER_H
#define DIFFTEST_WRAPPER_H

#include <stdbool.h>
#include <stdint.h>

// DiffTest 包裝器 API
// 提供簡單的介面讓 C 模擬器與 Verilog 參考模型進行比對

#ifdef __cplusplus
extern "C" {
#endif

// 初始化 DiffTest 系統
// verilog_path: Verilog 檔案路徑
// ram_base: RAM 基底位址
// ram_size: RAM 大小
// 返回: true 表示成功，false 表示失敗
bool difftest_init(const char* verilog_path, uint64_t ram_base, uint64_t ram_size);

// 關閉 DiffTest 系統
void difftest_shutdown(void);

// 重置 DiffTest (重置 Verilog 模型)
void difftest_reset(void);

// 執行 DiffTest 檢查
// pc: C 模擬器的程式計數器
// inst: 當前執行的指令
// gpr: C 模擬器的通用暫存器陣列 (32 個元素)
// mem_rdata: 記憶體讀取資料 (如果指令需要)
// 返回: true 表示比對成功，false 表示不匹配
bool difftest_check(uint64_t pc, uint64_t inst, uint64_t* gpr, uint64_t mem_rdata);

// 獲取 DiffTest 統計資訊
void difftest_get_stats(uint64_t* total_checks, uint64_t* mismatches);

// 檢查 DiffTest 是否啟用
bool difftest_is_enabled(void);

// 啟用/禁用波形輸出
void difftest_enable_waveform(bool enable);

// 簡單的 DiffTest 巨集
#ifdef ENABLE_DIFFTEST
    #define DIFFTEST_INIT() difftest_init("verilog/rv64_simple_core.v", 0x80000000, 128*1024*1024)
    #define DIFFTEST_SHUTDOWN() difftest_shutdown()
    #define DIFFTEST_RESET() difftest_reset()
    #define DIFFTEST_CHECK(pc, inst, gpr, mem_rdata) \
        if (!difftest_check(pc, inst, gpr, mem_rdata)) { \
            FATAL("DiffTest mismatch at PC=0x%016lx", pc); \
        }
    #define DIFFTEST_ENABLED() difftest_is_enabled()
#else
    #define DIFFTEST_INIT() (true)
    #define DIFFTEST_SHUTDOWN() ((void)0)
    #define DIFFTEST_RESET() ((void)0)
    #define DIFFTEST_CHECK(pc, inst, gpr, mem_rdata) ((void)0)
    #define DIFFTEST_ENABLED() (false)
#endif

#ifdef __cplusplus
}
#endif

#endif // DIFFTEST_WRAPPER_H