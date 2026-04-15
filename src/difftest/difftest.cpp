#include "difftest.h"
#include <iostream>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <verilated.h>
#include <verilated_vcd_c.h>

// 包含 Verilog 模型
#include "Vrv64_simple_core.h"
#include "Vrv64_simple_core___024root.h"

// DiffTest 內部結構
struct DiffTestContext {
    Vrv64_simple_core* verilog_model;
    VerilatedVcdC* vcd_trace;
    DiffTestConfig config;
    
    // 記憶體回調
    MemoryReadCallback mem_read_cb;
    MemoryWriteCallback mem_write_cb;
    void* mem_user_data;
    
    // 錯誤回調
    ErrorCallback error_cb;
    void* error_user_data;
    
    // 狀態追蹤
    uint64_t cycle_count;
    bool initialized;
    
    // 當前快照
    CPUSnapshot current_snapshot;
};

// 預設錯誤處理
static void default_error_callback(const char* message, void* user_data) {
    std::cerr << "[DIFFTEST ERROR] " << message << std::endl;
    std::exit(EXIT_FAILURE);
}

// 初始化 DiffTest
DiffTestHandle difftest_init(const DiffTestConfig* config) {
    DiffTestContext* ctx = new DiffTestContext();
    if (!ctx) {
        return nullptr;
    }
    
    // 複製配置
    ctx->config = *config;
    ctx->mem_read_cb = nullptr;
    ctx->mem_write_cb = nullptr;
    ctx->mem_user_data = nullptr;
    ctx->error_cb = default_error_callback;
    ctx->error_user_data = nullptr;
    ctx->cycle_count = 0;
    ctx->initialized = false;
    
    // 初始化 Verilator
    Verilated::commandArgs(0, nullptr);
    Verilated::traceEverOn(ctx->config.enable_waveform);
    
    // 建立 Verilog 模型
    ctx->verilog_model = new Vrv64_simple_core();
    
    // 建立波形追蹤
    if (ctx->config.enable_waveform) {
        ctx->vcd_trace = new VerilatedVcdC();
        ctx->verilog_model->trace(ctx->vcd_trace, 99);
        ctx->vcd_trace->open(ctx->config.vcd_path);
    } else {
        ctx->vcd_trace = nullptr;
    }
    
    // 重置模型
    difftest_reset(ctx);
    
    ctx->initialized = true;
    return ctx;
}

// 銷毀 DiffTest
void difftest_destroy(DiffTestHandle handle) {
    DiffTestContext* ctx = static_cast<DiffTestContext*>(handle);
    if (!ctx) return;
    
    if (ctx->vcd_trace) {
        ctx->vcd_trace->close();
        delete ctx->vcd_trace;
    }
    
    if (ctx->verilog_model) {
        ctx->verilog_model->final();
        delete ctx->verilog_model;
    }
    
    delete ctx;
}

// 重置 Verilog 模型
void difftest_reset(DiffTestHandle handle) {
    DiffTestContext* ctx = static_cast<DiffTestContext*>(handle);
    if (!ctx || !ctx->verilog_model) return;
    
    // 重置信號
    ctx->verilog_model->reset = 1;
    ctx->verilog_model->clk = 0;
    ctx->verilog_model->inst = 0;
    ctx->verilog_model->mem_rdata = 0;
    
    // 時鐘脈衝
    for (int i = 0; i < 10; i++) {
        ctx->verilog_model->clk = !ctx->verilog_model->clk;
        ctx->verilog_model->eval();
        if (ctx->vcd_trace) {
            ctx->vcd_trace->dump(static_cast<vluint64_t>(ctx->cycle_count * 10 + i));
        }
    }
    
    // 釋放重置
    ctx->verilog_model->reset = 0;
    ctx->verilog_model->eval();
    
    if (ctx->vcd_trace) {
        ctx->vcd_trace->dump(static_cast<vluint64_t>(ctx->cycle_count * 10 + 10));
    }
    
    ctx->cycle_count = 0;
    memset(&ctx->current_snapshot, 0, sizeof(CPUSnapshot));
}

// 執行一個時鐘週期
bool difftest_step(DiffTestHandle handle, uint64_t inst, uint64_t mem_rdata) {
    DiffTestContext* ctx = static_cast<DiffTestContext*>(handle);
    if (!ctx || !ctx->verilog_model) return false;
    
    // 設置輸入
    ctx->verilog_model->inst = inst;
    ctx->verilog_model->mem_rdata = mem_rdata;
    
    // 正時鐘邊緣
    ctx->verilog_model->clk = 0;
    ctx->verilog_model->eval();
    if (ctx->vcd_trace) {
        ctx->vcd_trace->dump(static_cast<vluint64_t>(ctx->cycle_count * 10));
    }
    
    ctx->verilog_model->clk = 1;
    ctx->verilog_model->eval();
    if (ctx->vcd_trace) {
        ctx->vcd_trace->dump(static_cast<vluint64_t>(ctx->cycle_count * 10 + 5));
    }
    
    // 更新快照
    ctx->current_snapshot.pc = ctx->verilog_model->pc;
    ctx->current_snapshot.inst = inst;
    ctx->current_snapshot.mem_addr = ctx->verilog_model->mem_addr;
    ctx->current_snapshot.mem_wdata = ctx->verilog_model->mem_wdata;
    ctx->current_snapshot.mem_write = ctx->verilog_model->mem_write;
    ctx->current_snapshot.mem_size = ctx->verilog_model->mem_size;
    ctx->current_snapshot.csr_mcycle = ctx->verilog_model->csr_mcycle;
    
    // 複製暫存器
    for (int i = 0; i < 32; i++) {
        ctx->current_snapshot.gpr[i] = ctx->verilog_model->regs[i];
    }
    
    ctx->cycle_count++;
    return true;
}

// 獲取 Verilog 模型狀態
bool difftest_get_snapshot(DiffTestHandle handle, CPUSnapshot* snapshot) {
    DiffTestContext* ctx = static_cast<DiffTestContext*>(handle);
    if (!ctx || !snapshot) return false;
    
    *snapshot = ctx->current_snapshot;
    return true;
}

// 比對 CPU 狀態
bool difftest_compare(DiffTestHandle handle, const CPUSnapshot* c_snapshot, const CPUSnapshot* verilog_snapshot) {
    if (!c_snapshot || !verilog_snapshot) return false;
    
    // 比對 PC
    if (c_snapshot->pc != verilog_snapshot->pc) {
        return false;
    }
    
    // 比對通用暫存器 (跳過 x0，它永遠為 0)
    for (int i = 1; i < 32; i++) {
        if (c_snapshot->gpr[i] != verilog_snapshot->gpr[i]) {
            return false;
        }
    }
    
    return true;
}

// 顯示比對錯誤
void difftest_display_mismatch(const CPUSnapshot* c_snapshot, const CPUSnapshot* verilog_snapshot, uint64_t inst) {
    std::cerr << "\n=== DIFFTEST MISMATCH DETECTED ===\n";
    std::cerr << "Instruction: 0x" << std::hex << inst << std::dec << "\n";
    std::cerr << "C Model PC: 0x" << std::hex << c_snapshot->pc << std::dec << "\n";
    std::cerr << "Verilog PC: 0x" << std::hex << verilog_snapshot->pc << std::dec << "\n\n";
    
    std::cerr << "Register Comparison:\n";
    std::cerr << "Reg  | C Model      | Verilog      | Match\n";
    std::cerr << "-----|--------------|--------------|-------\n";
    
    for (int i = 0; i < 32; i++) {
        bool match = (c_snapshot->gpr[i] == verilog_snapshot->gpr[i]);
        std::cerr << "x" << std::setw(2) << std::setfill(' ') << i << " | "
                  << "0x" << std::setw(12) << std::setfill('0') << std::hex << c_snapshot->gpr[i] << " | "
                  << "0x" << std::setw(12) << std::setfill('0') << std::hex << verilog_snapshot->gpr[i] << " | "
                  << (match ? "✓" : "✗") << std::dec << "\n";
        
        if (!match && i > 0) {  // x0 不比較
            std::cerr << "  MISMATCH in x" << i << ": "
                      << "C=0x" << std::hex << c_snapshot->gpr[i] << " "
                      << "Verilog=0x" << verilog_snapshot->gpr[i] << std::dec << "\n";
        }
    }
    
    std::cerr << "\nCycle Count: " << verilog_snapshot->csr_mcycle << "\n";
    std::cerr << "===================================\n";
}

// 設置記憶體回調
void difftest_set_memory_callbacks(DiffTestHandle handle,
                                   MemoryReadCallback read_cb,
                                   MemoryWriteCallback write_cb,
                                   void* user_data) {
    DiffTestContext* ctx = static_cast<DiffTestContext*>(handle);
    if (!ctx) return;
    
    ctx->mem_read_cb = read_cb;
    ctx->mem_write_cb = write_cb;
    ctx->mem_user_data = user_data;
}

// 設置錯誤回調
void difftest_set_error_callback(DiffTestHandle handle, ErrorCallback callback, void* user_data) {
    DiffTestContext* ctx = static_cast<DiffTestContext*>(handle);
    if (!ctx) return;
    
    ctx->error_cb = callback ? callback : default_error_callback;
    ctx->error_user_data = user_data;
}