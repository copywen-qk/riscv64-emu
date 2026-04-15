#include "difftest.h"
#include "../../include/common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// DiffTest 全域上下文
typedef struct {
    DiffTestHandle handle;
    bool enabled;
    uint64_t last_pc;
    uint64_t last_inst;
    uint64_t mismatch_count;
    uint64_t total_checks;
} DiffTestWrapper;

static DiffTestWrapper g_difftest = {0};

// 記憶體回調函數
static uint64_t memory_read_callback(uint64_t addr, uint8_t size, void* user_data) {
    (void)user_data;  // 未使用參數
    
    // 這裡需要從 C 模擬器的記憶體系統讀取
    // 暫時返回 0，實際使用時需要連接記憶體系統
    DEBUG("DiffTest memory read: addr=0x%016lx, size=%u", addr, size);
    return 0;
}

static void memory_write_callback(uint64_t addr, uint64_t data, uint8_t size, void* user_data) {
    (void)user_data;  // 未使用參數
    
    // 這裡需要寫入 C 模擬器的記憶體系統
    // 暫時只記錄，實際使用時需要連接記憶體系統
    DEBUG("DiffTest memory write: addr=0x%016lx, data=0x%016lx, size=%u", addr, data, size);
}

// 錯誤回調函數
static void error_callback(const char* message, void* user_data) {
    (void)user_data;  // 未使用參數
    FATAL("DiffTest error: %s", message);
}

// 初始化 DiffTest 系統
bool difftest_wrapper_init(const char* verilog_path, uint64_t ram_base, uint64_t ram_size) {
    if (g_difftest.enabled) {
        WARN("DiffTest already initialized");
        return true;
    }
    
    INFO("Initializing DiffTest system...");
    
    // 檢查 Verilator 是否可用
    if (system("which verilator > /dev/null 2>&1") != 0) {
        WARN("Verilator not found. DiffTest will be disabled.");
        g_difftest.enabled = false;
        return false;
    }
    
    DiffTestConfig config = {
        .verilog_path = verilog_path,
        .vcd_path = "difftest.vcd",
        .ram_base = ram_base,
        .ram_size = ram_size,
        .enable_waveform = false,  // 預設關閉波形輸出
        .random_seed = 12345
    };
    
    g_difftest.handle = difftest_init(&config);
    if (!g_difftest.handle) {
        ERROR("Failed to initialize DiffTest");
        g_difftest.enabled = false;
        return false;
    }
    
    // 設置回調函數
    difftest_set_memory_callbacks(g_difftest.handle,
                                  memory_read_callback,
                                  memory_write_callback,
                                  NULL);
    
    difftest_set_error_callback(g_difftest.handle, error_callback, NULL);
    
    g_difftest.enabled = true;
    g_difftest.mismatch_count = 0;
    g_difftest.total_checks = 0;
    
    INFO("DiffTest system initialized successfully");
    return true;
}

// 關閉 DiffTest 系統
void difftest_wrapper_shutdown(void) {
    if (!g_difftest.enabled || !g_difftest.handle) {
        return;
    }
    
    INFO("Shutting down DiffTest system...");
    
    // 顯示統計資訊
    if (g_difftest.total_checks > 0) {
        double match_rate = 100.0 * (1.0 - (double)g_difftest.mismatch_count / g_difftest.total_checks);
        INFO("DiffTest statistics: %lu checks, %lu mismatches (%.2f%% match rate)",
             g_difftest.total_checks, g_difftest.mismatch_count, match_rate);
    }
    
    difftest_destroy(g_difftest.handle);
    g_difftest.handle = NULL;
    g_difftest.enabled = false;
    
    INFO("DiffTest system shutdown complete");
}

// 重置 DiffTest
void difftest_wrapper_reset(void) {
    if (!g_difftest.enabled || !g_difftest.handle) {
        return;
    }
    
    difftest_reset(g_difftest.handle);
    g_difftest.last_pc = 0;
    g_difftest.last_inst = 0;
    
    DEBUG("DiffTest reset");
}

// 執行 DiffTest 檢查
bool difftest_wrapper_check(uint64_t pc, uint64_t inst, uint64_t* gpr, uint64_t mem_rdata) {
    if (!g_difftest.enabled || !g_difftest.handle) {
        return true;  // DiffTest 未啟用，總是返回成功
    }
    
    // 執行 Verilog 模型一個時鐘週期
    if (!difftest_step(g_difftest.handle, inst, mem_rdata)) {
        ERROR("DiffTest step failed");
        return false;
    }
    
    // 獲取 Verilog 模型快照
    CPUSnapshot verilog_snapshot;
    if (!difftest_get_snapshot(g_difftest.handle, &verilog_snapshot)) {
        ERROR("Failed to get Verilog snapshot");
        return false;
    }
    
    // 建立 C 模型快照
    CPUSnapshot c_snapshot;
    c_snapshot.pc = pc;
    c_snapshot.inst = inst;
    memcpy(c_snapshot.gpr, gpr, sizeof(uint64_t) * 32);
    c_snapshot.csr_mcycle = g_difftest.total_checks;
    
    // 比對狀態
    bool match = difftest_compare(g_difftest.handle, &c_snapshot, &verilog_snapshot);
    
    g_difftest.total_checks++;
    
    if (!match) {
        g_difftest.mismatch_count++;
        
        // 顯示不匹配詳情
        difftest_display_mismatch(&c_snapshot, &verilog_snapshot, inst);
        
        // 觸發錯誤回調
        if (g_difftest.mismatch_count == 1) {
            // 第一次不匹配，可能是初始化問題，只警告
            WARN("First DiffTest mismatch detected at PC=0x%016lx", pc);
        } else {
            // 後續不匹配，視為嚴重錯誤
            ERROR("DiffTest mismatch detected at PC=0x%016lx", pc);
            return false;
        }
    } else {
        DEBUG("DiffTest check passed at PC=0x%016lx", pc);
    }
    
    g_difftest.last_pc = pc;
    g_difftest.last_inst = inst;
    
    return match;
}

// 獲取 DiffTest 狀態
void difftest_wrapper_get_stats(uint64_t* total_checks, uint64_t* mismatches) {
    if (total_checks) *total_checks = g_difftest.total_checks;
    if (mismatches) *mismatches = g_difftest.mismatch_count;
}

// 檢查 DiffTest 是否啟用
bool difftest_wrapper_is_enabled(void) {
    return g_difftest.enabled;
}

// 啟用/禁用波形輸出
void difftest_wrapper_enable_waveform(bool enable) {
    // 注意：這個功能需要在初始化時設置
    // 這裡只是記錄設置
    if (enable) {
        INFO("Waveform output enabled (requires reinitialization)");
    } else {
        INFO("Waveform output disabled");
    }
}