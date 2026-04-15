#ifndef DIFFTEST_H
#define DIFFTEST_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// DiffTest 配置
typedef struct {
    const char* verilog_path;    // Verilog 檔案路徑
    const char* vcd_path;        // VCD 波形輸出路徑 (可選)
    uint64_t ram_base;           // RAM 基底位址
    uint64_t ram_size;           // RAM 大小
    bool enable_waveform;        // 是否啟用波形輸出
    uint32_t random_seed;        // 隨機種子
} DiffTestConfig;

// CPU 狀態快照 (用於比對)
typedef struct {
    uint64_t pc;                 // 程式計數器
    uint64_t gpr[32];            // 通用暫存器
    uint64_t csr_mcycle;         // 週期計數器
    uint64_t inst;               // 當前指令
    uint64_t mem_addr;           // 記憶體位址
    uint64_t mem_wdata;          // 記憶體寫入資料
    bool mem_write;              // 記憶體寫入使能
    uint8_t mem_size;            // 記憶體存取大小
} CPUSnapshot;

// DiffTest 句柄
typedef void* DiffTestHandle;

// 初始化 DiffTest
DiffTestHandle difftest_init(const DiffTestConfig* config);

// 銷毀 DiffTest
void difftest_destroy(DiffTestHandle handle);

// 重置 Verilog 模型
void difftest_reset(DiffTestHandle handle);

// 執行一個時鐘週期
bool difftest_step(DiffTestHandle handle, uint64_t inst, uint64_t mem_rdata);

// 獲取 Verilog 模型狀態
bool difftest_get_snapshot(DiffTestHandle handle, CPUSnapshot* snapshot);

// 比對 CPU 狀態
bool difftest_compare(DiffTestHandle handle, const CPUSnapshot* c_snapshot, const CPUSnapshot* verilog_snapshot);

// 顯示比對錯誤
void difftest_display_mismatch(const CPUSnapshot* c_snapshot, const CPUSnapshot* verilog_snapshot, uint64_t inst);

// 記憶體回調函數類型
typedef uint64_t (*MemoryReadCallback)(uint64_t addr, uint8_t size, void* user_data);
typedef void (*MemoryWriteCallback)(uint64_t addr, uint64_t data, uint8_t size, void* user_data);

// 設置記憶體回調
void difftest_set_memory_callbacks(DiffTestHandle handle,
                                   MemoryReadCallback read_cb,
                                   MemoryWriteCallback write_cb,
                                   void* user_data);

// 錯誤處理回調
typedef void (*ErrorCallback)(const char* message, void* user_data);
void difftest_set_error_callback(DiffTestHandle handle, ErrorCallback callback, void* user_data);

#ifdef __cplusplus
}
#endif

#endif // DIFFTEST_H