#ifndef CPU_H
#define CPU_H

#include "../../include/common.h"
#include "../memory/memory.h"

// RISC-V 暫存器定義
#define NUM_GPR 32
#define NUM_CSR 4096

// CSR 位址定義 (RISC-V Privileged Spec v1.12)
#define CSR_USTATUS    0x000
#define CSR_UIE        0x004
#define CSR_UTVEC      0x005
#define CSR_USCRATCH   0x040
#define CSR_UEPC       0x041
#define CSR_UCAUSE     0x042
#define CSR_UTVAL      0x043
#define CSR_UIP        0x044

#define CSR_SSTATUS    0x100
#define CSR_SEDELEG    0x102
#define CSR_SIDELEG    0x103
#define CSR_SIE        0x104
#define CSR_STVEC      0x105
#define CSR_SCOUNTEREN 0x106
#define CSR_SSCRATCH   0x140
#define CSR_SEPC       0x141
#define CSR_SCAUSE     0x142
#define CSR_STVAL      0x143
#define CSR_SIP        0x144
#define CSR_SATP       0x180
#define CSR_STIMECMP   0x30a

#define CSR_MSTATUS    0x300
#define CSR_MISA       0x301
#define CSR_MEDELEG    0x302
#define CSR_MIDELEG    0x303
#define CSR_MIE        0x304
#define CSR_MTVEC      0x305
#define CSR_MCOUNTEREN 0x306
#define CSR_MSCRATCH   0x340
#define CSR_MEPC       0x341
#define CSR_MCAUSE     0x342
#define CSR_MTVAL      0x343
#define CSR_MIP        0x344

#define CSR_MHARTID    0xF14

// PMP (Physical Memory Protection) CSR
#define CSR_PMPCFG0    0x3A0
#define CSR_PMPCFG1    0x3A1
#define CSR_PMPCFG2    0x3A2
#define CSR_PMPCFG3    0x3A3
#define CSR_PMPADDR0   0x3B0
#define CSR_PMPADDR1   0x3B1
#define CSR_PMPADDR2   0x3B2
#define CSR_PMPADDR3   0x3B3
#define CSR_PMPADDR4   0x3B4
#define CSR_PMPADDR5   0x3B5
#define CSR_PMPADDR6   0x3B6
#define CSR_PMPADDR7   0x3B7
#define CSR_PMPADDR8   0x3B8
#define CSR_PMPADDR9   0x3B9
#define CSR_PMPADDR10  0x3BA
#define CSR_PMPADDR11  0x3BB
#define CSR_PMPADDR12  0x3BC
#define CSR_PMPADDR13  0x3BD
#define CSR_PMPADDR14  0x3BE
#define CSR_PMPADDR15  0x3BF

#define CSR_MCYCLE     0xB00
#define CSR_MINSTRET   0xB02
#define CSR_MHPMCOUNTER3 0xB03
#define CSR_MHPMCOUNTER4 0xB04

#define CSR_MHPMEVENT3 0x323
#define CSR_MHPMEVENT4 0x324

#define CSR_CYCLE      0xC00
#define CSR_TIME       0xC01
#define CSR_INSTRET    0xC02
#define CSR_HPMCOUNTER3 0xC03
#define CSR_HPMCOUNTER4 0xC04



// 例外類型 (Exception Codes)
typedef enum {
    EXC_INST_ADDR_MISALIGNED = 0,
    EXC_INST_ACCESS_FAULT = 1,
    EXC_ILLEGAL_INST = 2,
    EXC_BREAKPOINT = 3,
    EXC_LOAD_ADDR_MISALIGNED = 4,
    EXC_LOAD_ACCESS_FAULT = 5,
    EXC_STORE_ADDR_MISALIGNED = 6,
    EXC_STORE_ACCESS_FAULT = 7,
    EXC_ECALL_U_MODE = 8,
    EXC_ECALL_S_MODE = 9,
    EXC_ECALL_M_MODE = 11,
    EXC_INST_PAGE_FAULT = 12,
    EXC_LOAD_PAGE_FAULT = 13,
    EXC_STORE_PAGE_FAULT = 15
} ExceptionType;

// 中斷類型 (Interrupt Codes)
typedef enum {
    INT_SOFTWARE_U = 0,
    INT_SOFTWARE_S = 1,
    INT_SOFTWARE_M = 3,
    INT_TIMER_U = 4,
    INT_TIMER_S = 5,
    INT_TIMER_M = 7,
    INT_EXTERNAL_U = 8,
    INT_EXTERNAL_S = 9,
    INT_EXTERNAL_M = 11
} InterruptType;

// CSR 存取權限
typedef enum {
    CSR_ACCESS_NONE = 0,  // 不可存取
    CSR_ACCESS_RO,        // 唯讀
    CSR_ACCESS_RW,        // 讀寫
    CSR_ACCESS_RS,        // 讀/設置
    CSR_ACCESS_RC         // 讀/清除
} CSRAccess;

// CSR 描述結構
typedef struct {
    u16 addr;           // CSR 位址
    const char *name;   // CSR 名稱
    CSRAccess access;   // 存取權限
    u64 reset_value;    // 重置值
    u64 mask;           // 寫入遮罩
} CSRDesc;

// 指令結構
typedef struct {
    u32 raw;            // 原始指令
    u8 opcode;          // 操作碼
    u8 rd;              // 目的暫存器
    u8 rs1;             // 來源暫存器 1
    u8 rs2;             // 來源暫存器 2
    u8 funct3;          // 功能碼 3
    u8 funct7;          // 功能碼 7
    i32 imm_i;          // I-type 立即數
    i32 imm_s;          // S-type 立即數
    i32 imm_b;          // B-type 立即數
    i32 imm_u;          // U-type 立即數
    i32 imm_j;          // J-type 立即數
} Instruction;

// 特權狀態快取
typedef struct {
    // 機器模式 CSR 快取
    u64 mstatus;
    u64 mepc;
    u64 mtvec;
    u64 mcause;
    u64 mscratch;
    u64 mtval;
    u64 mie;
    u64 mip;
    
    // 監督者模式 CSR 快取
    u64 sstatus;
    u64 sepc;
    u64 stvec;
    u64 scause;
    u64 sscratch;
    u64 stval;
    u64 sie;
    u64 sip;
    u64 satp;
    
    // 使用者模式 CSR 快取
    u64 ustatus;
    u64 uepc;
    u64 utvec;
    u64 ucause;
    u64 uscratch;
    u64 utval;
    u64 uie;
    u64 uip;
    
    // 中斷委派
    u64 mideleg;
    u64 medeleg;
    u64 sideleg;
    u64 sedeleg;
    
    // Trap 處理狀態
    bool trap_pending;
    u64 trap_cause;
    u64 trap_value;
    u64 trap_pc;
} PrivilegeState;

// CPU 狀態結構
typedef struct CPUState {
    // 通用暫存器
    u64 gpr[NUM_GPR];
    
    // 程式計數器
    u64 pc;
    u64 next_pc;
    
    // 控制與狀態暫存器
    u64 csr[NUM_CSR];
    
    // 特權等級
    PrivilegeLevel priv_level;
    
    // 特權狀態快取
    PrivilegeState priv;
    
    // 當前指令
    Instruction inst;
    
    // 性能計數器
    u64 inst_retired;
    u64 cycles;
    
    // 中斷狀態
    bool interrupts_enabled;
    u64 pending_interrupts;
    
    // 除錯狀態
    bool debug_mode;
    u64 last_pc;
} CPUState;

// CPU 創建與銷毀
CPUState *cpu_create(void);
void cpu_destroy(CPUState *cpu);
void cpu_reset(CPUState *cpu);

// 通用暫存器操作
u64 cpu_read_gpr(const CPUState *cpu, u8 reg);
void cpu_write_gpr(CPUState *cpu, u8 reg, u64 value);

// CSR 操作
u64 cpu_read_csr(const CPUState *cpu, u16 addr);
void cpu_write_csr(CPUState *cpu, u16 addr, u64 value);
u64 cpu_update_csr(CPUState *cpu, u16 addr, u64 value, u64 mask);

// CSR 系統指令
u64 cpu_csrrw(CPUState *cpu, u16 addr, u64 value);
u64 cpu_csrrs(CPUState *cpu, u16 addr, u64 value);
u64 cpu_csrrc(CPUState *cpu, u16 addr, u64 value);

// CSR 輔助函數
PrivilegeLevel cpu_csr_privilege(u16 addr);
bool cpu_check_csr_access(CPUState *cpu, u16 addr, bool write);
void cpu_update_csr_cache(CPUState *cpu);

// 特權指令
void cpu_execute_ecall(CPUState *cpu);
void cpu_execute_ebreak(CPUState *cpu);
void cpu_execute_mret(CPUState *cpu);
void cpu_execute_sret(CPUState *cpu);
void cpu_execute_wfi(CPUState *cpu);

// 中斷與例外處理
void cpu_request_interrupt(CPUState *cpu, InterruptType type);
void cpu_handle_interrupts(CPUState *cpu);
void cpu_raise_exception(CPUState *cpu, ExceptionType type, u64 tval);
void cpu_take_trap(CPUState *cpu, u64 cause, u64 tval);
bool cpu_check_interrupts(CPUState *cpu);

// 指令執行
int cpu_execute_one(CPUState *cpu, Memory *mem);
int cpu_execute(CPUState *cpu, Memory *mem);

// 記憶體存取 (使用虛擬位址)
MemoryError cpu_vaddr_read(CPUState *cpu, Memory *mem, u64 vaddr, u64 *value, u8 size);
MemoryError cpu_vaddr_write(CPUState *cpu, Memory *mem, u64 vaddr, u64 value, u8 size);
MemoryError cpu_vaddr_read8(CPUState *cpu, Memory *mem, u64 vaddr, u8 *value);
MemoryError cpu_vaddr_read16(CPUState *cpu, Memory *mem, u64 vaddr, u16 *value);
MemoryError cpu_vaddr_read32(CPUState *cpu, Memory *mem, u64 vaddr, u32 *value);
MemoryError cpu_vaddr_read64(CPUState *cpu, Memory *mem, u64 vaddr, u64 *value);
MemoryError cpu_vaddr_write8(CPUState *cpu, Memory *mem, u64 vaddr, u8 value);
MemoryError cpu_vaddr_write16(CPUState *cpu, Memory *mem, u64 vaddr, u16 value);
MemoryError cpu_vaddr_write32(CPUState *cpu, Memory *mem, u64 vaddr, u32 value);
MemoryError cpu_vaddr_write64(CPUState *cpu, Memory *mem, u64 vaddr, u64 value);

// 指令擷取
MemoryError cpu_fetch_instruction(CPUState *cpu, Memory *mem, u64 vaddr, u32 *inst);

// 除錯與狀態傾印
void cpu_dump_registers(const CPUState *cpu);
void cpu_dump_csrs(const CPUState *cpu);
void cpu_dump_privilege_state(const CPUState *cpu);

// 斷點操作
void cpu_set_breakpoint(CPUState *cpu, u64 addr);
void cpu_clear_breakpoint(CPUState *cpu, u64 addr);

// 性能計數器
u64 cpu_get_inst_retired(const CPUState *cpu);
u64 cpu_get_cycles(const CPUState *cpu);
void cpu_reset_counters(CPUState *cpu);

#endif // CPU_H