#include "cpu.h"
#include "execute.h"
#include "decode.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

// CSR 描述表
static const CSRDesc csr_table[] = {
    // 機器模式 CSR
    {CSR_MSTATUS,    "mstatus",    CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MISA,       "misa",       CSR_ACCESS_RW, 0x8000000000101100, 0xFFFFFFFFFFFFFFFF}, // RV64IMSU
    {CSR_MEDELEG,    "medeleg",    CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MIDELEG,    "mideleg",    CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MIE,        "mie",        CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MTVEC,      "mtvec",      CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MCOUNTEREN, "mcounteren", CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MSCRATCH,   "mscratch",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MEPC,       "mepc",       CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MCAUSE,     "mcause",     CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MTVAL,      "mtval",      CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MIP,        "mip",        CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MHARTID,    "mhartid",    CSR_ACCESS_RO, 0x00000000, 0xFFFFFFFFFFFFFFFF}, // 硬體執行緒 ID (唯讀)

    // PMP CSR (簡化實現，只接受寫入)
    {CSR_PMPCFG0,    "pmpcfg0",    CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPCFG1,    "pmpcfg1",    CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPCFG2,    "pmpcfg2",    CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPCFG3,    "pmpcfg3",    CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR0,   "pmpaddr0",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR1,   "pmpaddr1",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR2,   "pmpaddr2",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR3,   "pmpaddr3",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR4,   "pmpaddr4",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR5,   "pmpaddr5",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR6,   "pmpaddr6",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR7,   "pmpaddr7",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR8,   "pmpaddr8",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR9,   "pmpaddr9",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR10,  "pmpaddr10",  CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR11,  "pmpaddr11",  CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR12,  "pmpaddr12",  CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR13,  "pmpaddr13",  CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR14,  "pmpaddr14",  CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_PMPADDR15,  "pmpaddr15",  CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},

    // 監督者模式 CSR
    {CSR_SSTATUS,    "sstatus",    CSR_ACCESS_RW, 0x00000000, 0x80000003000DE132},
    {CSR_SEDELEG,    "sedeleg",    CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_SIDELEG,    "sideleg",    CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_SIE,        "sie",        CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_STVEC,      "stvec",      CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_SCOUNTEREN, "scounteren", CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_SSCRATCH,   "sscratch",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_SEPC,       "sepc",       CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_SCAUSE,     "scause",     CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_STVAL,      "stval",      CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_SIP,        "sip",        CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_SATP,       "satp",       CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_STIMECMP,   "stimecmp",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF}, // Supervisor Time Compare

    // 使用者模式 CSR
    {CSR_USTATUS,    "ustatus",    CSR_ACCESS_RW, 0x00000000, 0x00000000000DE132},
    {CSR_UIE,        "uie",        CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_UTVEC,      "utvec",      CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_USCRATCH,   "uscratch",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_UEPC,       "uepc",       CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_UCAUSE,     "ucause",     CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_UTVAL,      "utval",      CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_UIP,        "uip",        CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},

    // 性能計數器
    {CSR_MCYCLE,     "mcycle",     CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_MINSTRET,   "minstret",   CSR_ACCESS_RW, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_CYCLE,      "cycle",      CSR_ACCESS_RO, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_TIME,       "time",       CSR_ACCESS_RO, 0x00000000, 0xFFFFFFFFFFFFFFFF},
    {CSR_INSTRET,    "instret",    CSR_ACCESS_RO, 0x00000000, 0xFFFFFFFFFFFFFFFF},
};

static const size_t csr_table_size = sizeof(csr_table) / sizeof(csr_table[0]);

// 查找 CSR 描述
static const CSRDesc *find_csr_desc(u16 addr) {
    for (size_t i = 0; i < csr_table_size; i++) {
        if (csr_table[i].addr == addr) {
            return &csr_table[i];
        }
    }
    return NULL;
}

// 檢查 CSR 存取權限
static bool check_csr_access(const CPUState *cpu, u16 addr, bool write) {
    const CSRDesc *desc = find_csr_desc(addr);
    if (!desc) {
        return false;  // CSR 不存在
    }

    // 檢查特權等級
    PrivilegeLevel csr_priv = cpu_csr_privilege(addr);
    if (cpu->priv_level < csr_priv) {
        return false;  // 特權等級不足
    }

    // 檢查存取權限
    if (write) {
        return (desc->access == CSR_ACCESS_RW ||
                desc->access == CSR_ACCESS_RS ||
                desc->access == CSR_ACCESS_RC);
    } else {
        return (desc->access != CSR_ACCESS_NONE);
    }
}

// 根據 CSR 位址判斷特權等級
PrivilegeLevel cpu_csr_privilege(u16 addr) {
    if (addr >= 0xC00 && addr <= 0xCFF) {
        return PRIV_U;  // 使用者模式唯讀 CSR
    } else if (addr >= 0x100 && addr <= 0x1FF) {
        return PRIV_S;  // 監督者模式 CSR
    } else if (addr >= 0x300 && addr <= 0x3FF) {
        return PRIV_M;  // 機器模式 CSR
    } else if (addr <= 0x0FF) {  // addr >= 0x000 總是為真，因為 addr 是 u16
        return PRIV_U;  // 使用者模式 CSR
    } else {
        return PRIV_M;  // 預設為機器模式
    }
}

// 創建 CPU
CPUState *cpu_create(void) {
    CPUState *cpu = (CPUState *)malloc(sizeof(CPUState));
    if (!cpu) {
        FATAL("Failed to allocate CPU state");
        return NULL;
    }

    memset(cpu, 0, sizeof(CPUState));
    cpu_reset(cpu);

    INFO("CPU created");
    return cpu;
}

// 銷毀 CPU
void cpu_destroy(CPUState *cpu) {
    if (cpu) {
        free(cpu);
        INFO("CPU destroyed");
    }
}

// 重置 CPU
void cpu_reset(CPUState *cpu) {
    // 重置通用暫存器
    memset(cpu->gpr, 0, sizeof(cpu->gpr));

    // 重置程式計數器
    cpu->pc = 0x80000000;
    cpu->next_pc = cpu->pc + 4;

    // 重置 CSR
    memset(cpu->csr, 0, sizeof(cpu->csr));

    // 設置 CSR 重置值
    for (size_t i = 0; i < csr_table_size; i++) {
        const CSRDesc *desc = &csr_table[i];
        cpu->csr[desc->addr] = desc->reset_value;
    }

    // 設置特權等級為機器模式
    cpu->priv_level = PRIV_M;

    // 重置性能計數器
    cpu->inst_retired = 0;
    cpu->cycles = 0;

    // 重置中斷狀態
    cpu->interrupts_enabled = false;
    cpu->pending_interrupts = 0;

    // 重置除錯狀態
    cpu->debug_mode = false;
    cpu->last_pc = 0;

    // 重置特權狀態
    memset(&cpu->priv, 0, sizeof(cpu->priv));

    // 更新 CSR 快取
    cpu_update_csr_cache(cpu);

    INFO("CPU reset, PC = 0x%016lx, privilege = %d", cpu->pc, cpu->priv_level);
}

// 讀取通用暫存器
u64 cpu_read_gpr(const CPUState *cpu, u8 reg) {
    if (reg >= NUM_GPR) {
        FATAL("Invalid GPR register: %u", reg);
        return 0;
    }
    return cpu->gpr[reg];
}

// 寫入通用暫存器
void cpu_write_gpr(CPUState *cpu, u8 reg, u64 value) {
    if (reg >= NUM_GPR) {
        FATAL("Invalid GPR register: %u", reg);
        return;
    }

    // x0 永遠為 0
    if (reg == 0) {
        return;
    }

    cpu->gpr[reg] = value;
}

// 讀取 CSR
u64 cpu_read_csr(const CPUState *cpu, u16 addr) {
    if (!check_csr_access(cpu, addr, false)) {
        cpu_raise_exception((CPUState *)cpu, EXC_ILLEGAL_INST, addr);
        return 0;
    }

    if (addr >= NUM_CSR) {
        FATAL("Invalid CSR address: 0x%03x", addr);
        return 0;
    }

    return cpu->csr[addr];
}

// 寫入 CSR
void cpu_write_csr(CPUState *cpu, u16 addr, u64 value) {
    if (!check_csr_access(cpu, addr, true)) {
        cpu_raise_exception(cpu, EXC_ILLEGAL_INST, addr);
        return;
    }

    if (addr >= NUM_CSR) {
        FATAL("Invalid CSR address: 0x%03x", addr);
        return;
    }

    const CSRDesc *desc = find_csr_desc(addr);
    if (desc) {
        // 應用寫入遮罩
        u64 masked_value = value & desc->mask;
        cpu->csr[addr] = masked_value;

        // 更新快取
        cpu_update_csr_cache(cpu);
    }
}

// 更新 CSR (使用遮罩)
u64 cpu_update_csr(CPUState *cpu, u16 addr, u64 value, u64 mask) {
    if (!check_csr_access(cpu, addr, true)) {
        cpu_raise_exception(cpu, EXC_ILLEGAL_INST, addr);
        return 0;
    }

    if (addr >= NUM_CSR) {
        FATAL("Invalid CSR address: 0x%03x", addr);
        return 0;
    }

    const CSRDesc *desc = find_csr_desc(addr);
    if (!desc) {
        cpu_raise_exception(cpu, EXC_ILLEGAL_INST, addr);
        return 0;
    }

    u64 old_value = cpu->csr[addr];
    u64 new_value = (old_value & ~mask) | (value & mask & desc->mask);
    cpu->csr[addr] = new_value;

    // 更新快取
    cpu_update_csr_cache(cpu);

    return old_value;
}

// CSR 系統指令實作
u64 cpu_csrrw(CPUState *cpu, u16 addr, u64 value) {
    u64 old_value = cpu_read_csr(cpu, addr);
    cpu_write_csr(cpu, addr, value);
    return old_value;
}

u64 cpu_csrrs(CPUState *cpu, u16 addr, u64 value) {
    u64 old_value = cpu_read_csr(cpu, addr);
    if (value != 0) {
        cpu_write_csr(cpu, addr, old_value | value);
    }
    return old_value;
}

u64 cpu_csrrc(CPUState *cpu, u16 addr, u64 value) {
    u64 old_value = cpu_read_csr(cpu, addr);
    if (value != 0) {
        cpu_write_csr(cpu, addr, old_value & ~value);
    }
    return old_value;
}

// 更新 CSR 快取
void cpu_update_csr_cache(CPUState *cpu) {
    // 機器模式 CSR
    cpu->priv.mstatus = cpu->csr[CSR_MSTATUS];
    cpu->priv.mepc = cpu->csr[CSR_MEPC];
    cpu->priv.mtvec = cpu->csr[CSR_MTVEC];
    cpu->priv.mcause = cpu->csr[CSR_MCAUSE];
    cpu->priv.mscratch = cpu->csr[CSR_MSCRATCH];
    cpu->priv.mtval = cpu->csr[CSR_MTVAL];
    cpu->priv.mie = cpu->csr[CSR_MIE];
    cpu->priv.mip = cpu->csr[CSR_MIP];

    // 監督者模式 CSR
    cpu->priv.sstatus = cpu->csr[CSR_SSTATUS];
    cpu->priv.sepc = cpu->csr[CSR_SEPC];
    cpu->priv.stvec = cpu->csr[CSR_STVEC];
    cpu->priv.scause = cpu->csr[CSR_SCAUSE];
    cpu->priv.sscratch = cpu->csr[CSR_SSCRATCH];
    cpu->priv.stval = cpu->csr[CSR_STVAL];
    cpu->priv.sie = cpu->csr[CSR_SIE];
    cpu->priv.sip = cpu->csr[CSR_SIP];
    cpu->priv.satp = cpu->csr[CSR_SATP];

    // 使用者模式 CSR
    cpu->priv.ustatus = cpu->csr[CSR_USTATUS];
    cpu->priv.uepc = cpu->csr[CSR_UEPC];
    cpu->priv.utvec = cpu->csr[CSR_UTVEC];
    cpu->priv.ucause = cpu->csr[CSR_UCAUSE];
    cpu->priv.uscratch = cpu->csr[CSR_USCRATCH];
    cpu->priv.utval = cpu->csr[CSR_UTVAL];
    cpu->priv.uie = cpu->csr[CSR_UIE];
    cpu->priv.uip = cpu->csr[CSR_UIP];

    // 中斷委派
    cpu->priv.mideleg = cpu->csr[CSR_MIDELEG];
    cpu->priv.medeleg = cpu->csr[CSR_MEDELEG];
    cpu->priv.sideleg = cpu->csr[CSR_SIDELEG];
    cpu->priv.sedeleg = cpu->csr[CSR_SEDELEG];
}

// 檢查 CSR 存取權限 (公開介面)
bool cpu_check_csr_access(CPUState *cpu, u16 addr, bool write) {
    return check_csr_access(cpu, addr, write);
}

// 執行 ECALL 指令
void cpu_execute_ecall(CPUState *cpu) {
    ExceptionType exc_type;

    switch (cpu->priv_level) {
        case PRIV_U:
            exc_type = EXC_ECALL_U_MODE;
            break;
        case PRIV_S:
            exc_type = EXC_ECALL_S_MODE;
            break;
        case PRIV_M:
            exc_type = EXC_ECALL_M_MODE;
            break;
        default:
            exc_type = EXC_ECALL_M_MODE;
            break;
    }

    cpu_raise_exception(cpu, exc_type, 0);
}

// 執行 EBREAK 指令
void cpu_execute_ebreak(CPUState *cpu) {
    cpu_raise_exception(cpu, EXC_BREAKPOINT, cpu->pc);
}

// 執行 MRET 指令
void cpu_execute_mret(CPUState *cpu) {
    // 檢查特權等級
    if (cpu->priv_level != PRIV_M) {
        cpu_raise_exception(cpu, EXC_ILLEGAL_INST, 0);
        return;
    }

    // 從 mepc 恢復 PC
    cpu->pc = cpu->priv.mepc;

    // 恢復 mstatus
    // 這裡需要實作 mstatus 的 MPP 和 MIE 位元恢復
    // 簡化版本:直接設置為機器模式
    cpu->priv_level = PRIV_M;

    // 調試輸出
    printf("[DEBUG] MRET: mepc=0x%016lx, new PC=0x%016lx\n", cpu->priv.mepc, cpu->pc);
    printf("[DEBUG] MRET: mstatus=0x%016lx\n", cpu->csr[CSR_MSTATUS]);
    
    INFO("MRET: returning to PC=0x%016lx", cpu->pc);
}

// 執行 SRET 指令
void cpu_execute_sret(CPUState *cpu) {
    // 檢查特權等級
    if (cpu->priv_level < PRIV_S) {
        cpu_raise_exception(cpu, EXC_ILLEGAL_INST, 0);
        return;
    }

    // 從 sepc 恢復 PC
    cpu->pc = cpu->priv.sepc;

    // 恢復 sstatus
    // 這裡需要實作 sstatus 的 SPP 和 SIE 位元恢復
    // 簡化版本:設置為監督者模式
    cpu->priv_level = PRIV_S;

    INFO("SRET: returning to PC=0x%016lx", cpu->pc);
}

// 執行 WFI 指令 (Wait For Interrupt)
void cpu_execute_wfi(CPUState *cpu) {
    // 簡化實作：什麼都不做，繼續執行下一條指令
    (void)cpu;  // 避免未使用參數警告
    INFO("WFI: waiting for interrupt (not implemented)");
}

// 請求中斷
void cpu_request_interrupt(CPUState *cpu, InterruptType type) {
    u64 mask = 1ULL << type;
    cpu->pending_interrupts |= mask;

    DEBUG("Interrupt requested: type=%d, pending=0x%016lx", type, cpu->pending_interrupts);
}

// 處理中斷
void cpu_handle_interrupts(CPUState *cpu) {
    if (!cpu->interrupts_enabled || cpu->pending_interrupts == 0) {
        return;
    }

    // 檢查是否有待處理的中斷
    // 簡化實作:處理第一個待處理的中斷
    for (int i = 0; i < 64; i++) {
        if (cpu->pending_interrupts & (1ULL << i)) {
            u64 cause = 0x80000000ULL | i;  // 設置中斷位元

            // 根據特權等級決定使用哪個 trap vector
            if (cpu->priv_level == PRIV_M) {
                cpu_take_trap(cpu, cause, 0);
            } else if (cpu->priv_level == PRIV_S) {
                // 檢查是否委派給 S 模式
                if (cpu->priv.mideleg & (1ULL << i)) {
                    cpu_take_trap(cpu, cause, 0);
                } else {
                    // 提升到 M 模式
                    cpu->priv_level = PRIV_M;
                    cpu_take_trap(cpu, cause, 0);
                }
            }

            // 清除中斷標誌
            cpu->pending_interrupts &= ~(1ULL << i);
            break;
        }
    }
}

// 引發例外
void cpu_raise_exception(CPUState *cpu, ExceptionType type, u64 tval) {
    cpu_take_trap(cpu, (u64)type, tval);
}

// 處理 trap (中斷或例外)
void cpu_take_trap(CPUState *cpu, u64 cause, u64 tval) {
    // 保存當前狀態
    u64 epc = cpu->pc;

    // 根據特權等級決定處理方式
    if (cpu->priv_level == PRIV_M) {
        // 機器模式 trap
        cpu->csr[CSR_MEPC] = epc;
        cpu->csr[CSR_MCAUSE] = cause;
        cpu->csr[CSR_MTVAL] = tval;

        // 保存 mstatus
        // 簡化:只保存 MPP 和 MIE

        // 跳轉到 mtvec
        u64 mtvec = cpu->priv.mtvec;
        cpu->pc = mtvec & ~0x3;  // 清除模式位元

        // 設置特權等級為機器模式
        cpu->priv_level = PRIV_M;

        INFO("M-mode trap: cause=0x%016lx, epc=0x%016lx, tval=0x%016lx",
              cause, epc, tval);
    } else if (cpu->priv_level == PRIV_S) {
        // 監督者模式 trap
        cpu->csr[CSR_SEPC] = epc;
        cpu->csr[CSR_SCAUSE] = cause;
        cpu->csr[CSR_STVAL] = tval;

        // 保存 sstatus
        // 簡化:只保存 SPP 和 SIE

        // 跳轉到 stvec
        u64 stvec = cpu->priv.stvec;
        cpu->pc = stvec & ~0x3;  // 清除模式位元

        // 設置特權等級為監督者模式
        cpu->priv_level = PRIV_S;

        INFO("S-mode trap: cause=0x%016lx, epc=0x%016lx, tval=0x%016lx",
              cause, epc, tval);
    } else {
        // 使用者模式 trap (提升到 S 或 M 模式)
        // 簡化:提升到機器模式
        cpu->priv_level = PRIV_M;
        cpu_take_trap(cpu, cause, tval);
    }

    // 更新 CSR 快取
    cpu_update_csr_cache(cpu);
}

// 檢查中斷
bool cpu_check_interrupts(CPUState *cpu) {
    return cpu->pending_interrupts != 0;
}

// 執行一個指令
int cpu_execute_one(CPUState *cpu, Memory *mem) {
    // 檢查中斷
    cpu_handle_interrupts(cpu);

    // 提取指令 (使用虛擬記憶體)
    u32 inst;
    MemoryError err = cpu_fetch_instruction(cpu, mem, cpu->pc, &inst);
    if (err != MEM_OK) {
        // 根據錯誤類型引發適當的例外
        if (err == MEM_ERR_PAGE_FAULT) {
            cpu_raise_exception(cpu, EXC_INST_PAGE_FAULT, cpu->pc);
        } else if (err == MEM_ERR_PERMISSION) {
            cpu_raise_exception(cpu, EXC_INST_ACCESS_FAULT, cpu->pc);
        } else {
            cpu_raise_exception(cpu, EXC_INST_ACCESS_FAULT, cpu->pc);
        }
        return -1;
    }

    // 除錯: 顯示提取的指令
    DEBUG("Fetch PC=0x%016lx, inst=0x%08x", cpu->pc, inst);

    // 解析指令
    decode_instruction(cpu, inst);

    // 提取立即數
    // I-type
    i32 imm_i_raw = (inst >> 20) & 0xFFF;
    // 符號擴展 12 位元立即數到 32 位元
    if (imm_i_raw & 0x800) {
        imm_i_raw |= 0xFFFFF000;
    }
    cpu->inst.imm_i = imm_i_raw;
    // S-type
    cpu->inst.imm_s = (i32)(((inst >> 25) << 5) | ((inst >> 7) & 0x1F));
    // B-type
    cpu->inst.imm_b = (i32)(((inst >> 31) << 12) | ((inst >> 7) & 0x1) << 11 |
                           ((inst >> 25) & 0x3F) << 5 | ((inst >> 8) & 0xF) << 1);
    // U-type
    cpu->inst.imm_u = (i32)(inst & 0xFFFFF000);
    // J-type
    cpu->inst.imm_j = (i32)(((inst >> 31) << 20) | ((inst >> 12) & 0xFF) << 12 |
                           ((inst >> 20) & 0x1) << 11 | ((inst >> 21) & 0x3FF) << 1);

    // 保存當前 PC
    cpu->last_pc = cpu->pc;

    // 執行指令
    ExecResult exec_result = execute_instruction(cpu, mem);
    if (exec_result != EXEC_OK) {
        // 處理執行錯誤
        switch (exec_result) {
            case EXEC_ILLEGAL_INST:
                cpu_raise_exception(cpu, EXC_ILLEGAL_INST, inst);
                break;
            case EXEC_TRAP:
                // trap 已在 execute_instruction 中處理
                break;
            case EXEC_HALT:
                // 停止執行
                DEBUG("CPU halted");
                return -2;
            default:
                cpu_raise_exception(cpu, EXC_ILLEGAL_INST, inst);
                break;
        }
        return -1;
    }

    // 更新 PC (指令執行可能已經修改了 next_pc)
    cpu->pc = cpu->next_pc;
    cpu->next_pc = cpu->pc + 4;

    // 更新性能計數器
    cpu->inst_retired++;
    cpu->cycles++;

    return 0;
}

// 執行多個指令
int cpu_execute(CPUState *cpu, Memory *mem) {
    int count = 0;
    int max_instructions = 1000;  // 安全限制

    while (count < max_instructions) {
        if (cpu_execute_one(cpu, mem) < 0) {
            return -1;
        }
        count++;
    }

    return count;
}

// 傾印暫存器
void cpu_dump_registers(const CPUState *cpu) {
    printf("=== CPU Registers ===\n");
    for (int i = 0; i < 32; i++) {
        printf("x%2d: 0x%016lx", i, cpu->gpr[i]);
        if (i % 2 == 1) printf("\n");
        else printf("  ");
    }
    printf("PC : 0x%016lx\n", cpu->pc);
    printf("Privilege: %d\n", cpu->priv_level);
}

// 傾印 CSR
void cpu_dump_csrs(const CPUState *cpu) {
    printf("=== Control and Status Registers ===\n");

    // 機器模式 CSR
    printf("Machine Mode:\n");
    printf("  mstatus : 0x%016lx\n", cpu->priv.mstatus);
    printf("  mepc    : 0x%016lx\n", cpu->priv.mepc);
    printf("  mtvec   : 0x%016lx\n", cpu->priv.mtvec);
    printf("  mcause  : 0x%016lx\n", cpu->priv.mcause);
    printf("  mtval   : 0x%016lx\n", cpu->priv.mtval);
    printf("  mie     : 0x%016lx\n", cpu->priv.mie);
    printf("  mip     : 0x%016lx\n", cpu->priv.mip);

    // 監督者模式 CSR
    printf("Supervisor Mode:\n");
    printf("  sstatus : 0x%016lx\n", cpu->priv.sstatus);
    printf("  sepc    : 0x%016lx\n", cpu->priv.sepc);
    printf("  stvec   : 0x%016lx\n", cpu->priv.stvec);
    printf("  scause  : 0x%016lx\n", cpu->priv.scause);
    printf("  stval   : 0x%016lx\n", cpu->priv.stval);
    printf("  satp    : 0x%016lx\n", cpu->priv.satp);

    // 性能計數器
    printf("Performance Counters:\n");
    printf("  mcycle  : 0x%016lx\n", cpu->csr[CSR_MCYCLE]);
    printf("  minstret: 0x%016lx\n", cpu->csr[CSR_MINSTRET]);
}

// 傾印特權狀態
void cpu_dump_privilege_state(const CPUState *cpu) {
    printf("=== Privilege State ===\n");
    printf("Current Privilege: ");
    switch (cpu->priv_level) {
        case PRIV_U: printf("User\n"); break;
        case PRIV_S: printf("Supervisor\n"); break;
        case PRIV_M: printf("Machine\n"); break;
        default: printf("Unknown\n"); break;
    }

    printf("Interrupts: %s\n", cpu->interrupts_enabled ? "enabled" : "disabled");
    printf("Pending Interrupts: 0x%016lx\n", cpu->pending_interrupts);
    printf("Trap Pending: %s\n", cpu->priv.trap_pending ? "yes" : "no");

    if (cpu->priv.trap_pending) {
        printf("  Cause: 0x%016lx\n", cpu->priv.trap_cause);
        printf("  Value: 0x%016lx\n", cpu->priv.trap_value);
        printf("  PC   : 0x%016lx\n", cpu->priv.trap_pc);
    }
}

// 設置斷點
void cpu_set_breakpoint(CPUState *cpu, u64 addr) {
    // 簡化實作：只記錄斷點位址
    (void)cpu;  // 避免未使用參數警告
    INFO("Breakpoint set at 0x%016lx", addr);
}

// 清除斷點
void cpu_clear_breakpoint(CPUState *cpu, u64 addr) {
    (void)cpu;  // 避免未使用參數警告
    INFO("Breakpoint cleared at 0x%016lx", addr);
}

// 獲取指令計數
u64 cpu_get_inst_retired(const CPUState *cpu) {
    return cpu->inst_retired;
}

// 獲取週期計數
u64 cpu_get_cycles(const CPUState *cpu) {
    return cpu->cycles;
}

// 重置計數器
void cpu_reset_counters(CPUState *cpu) {
    cpu->inst_retired = 0;
    cpu->cycles = 0;
    cpu->csr[CSR_MCYCLE] = 0;
    cpu->csr[CSR_MINSTRET] = 0;
    cpu_update_csr_cache(cpu);

    INFO("Performance counters reset");
}

// 虛擬記憶體存取函數
MemoryError cpu_vaddr_read(CPUState *cpu, Memory *mem, u64 vaddr, u64 *value, u8 size) {
    if (!cpu || !mem || !value) {
        return MEM_ERR_INVALID_ADDR;
    }
    
    return vaddr_read(mem, vaddr, value, size, cpu->priv_level);
}

MemoryError cpu_vaddr_write(CPUState *cpu, Memory *mem, u64 vaddr, u64 value, u8 size) {
    if (!cpu || !mem) {
        return MEM_ERR_INVALID_ADDR;
    }
    
    return vaddr_write(mem, vaddr, value, size, cpu->priv_level);
}

MemoryError cpu_vaddr_read8(CPUState *cpu, Memory *mem, u64 vaddr, u8 *value) {
    u64 temp;
    MemoryError err = cpu_vaddr_read(cpu, mem, vaddr, &temp, 1);
    if (err == MEM_OK) {
        *value = (u8)temp;
    }
    return err;
}

MemoryError cpu_vaddr_read16(CPUState *cpu, Memory *mem, u64 vaddr, u16 *value) {
    u64 temp;
    MemoryError err = cpu_vaddr_read(cpu, mem, vaddr, &temp, 2);
    if (err == MEM_OK) {
        *value = (u16)temp;
    }
    return err;
}

MemoryError cpu_vaddr_read32(CPUState *cpu, Memory *mem, u64 vaddr, u32 *value) {
    u64 temp;
    MemoryError err = cpu_vaddr_read(cpu, mem, vaddr, &temp, 4);
    if (err == MEM_OK) {
        *value = (u32)temp;
    }
    return err;
}

MemoryError cpu_vaddr_read64(CPUState *cpu, Memory *mem, u64 vaddr, u64 *value) {
    return cpu_vaddr_read(cpu, mem, vaddr, value, 8);
}

MemoryError cpu_vaddr_write8(CPUState *cpu, Memory *mem, u64 vaddr, u8 value) {
    return cpu_vaddr_write(cpu, mem, vaddr, value, 1);
}

MemoryError cpu_vaddr_write16(CPUState *cpu, Memory *mem, u64 vaddr, u16 value) {
    return cpu_vaddr_write(cpu, mem, vaddr, value, 2);
}

MemoryError cpu_vaddr_write32(CPUState *cpu, Memory *mem, u64 vaddr, u32 value) {
    return cpu_vaddr_write(cpu, mem, vaddr, value, 4);
}

MemoryError cpu_vaddr_write64(CPUState *cpu, Memory *mem, u64 vaddr, u64 value) {
    return cpu_vaddr_write(cpu, mem, vaddr, value, 8);
}

// 指令擷取
MemoryError cpu_fetch_instruction(CPUState *cpu, Memory *mem, u64 vaddr, u32 *inst) {
    if (!cpu || !mem || !inst) {
        return MEM_ERR_INVALID_ADDR;
    }
    
    u32 value;
    MemoryError err = vaddr_read32(mem, vaddr, &value, cpu->priv_level);
    if (err == MEM_OK) {
        *inst = value;
    }
    return err;
}