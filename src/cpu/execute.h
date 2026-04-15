#ifndef EXECUTE_H
#define EXECUTE_H

#include "cpu.h"
#include "../memory/memory.h"

// 執行結果
typedef enum {
    EXEC_OK = 0,           // 執行成功
    EXEC_ILLEGAL_INST,     // 非法指令
    EXEC_MEM_ERROR,        // 記憶體錯誤
    EXEC_TRAP,             // 觸發 trap (中斷/例外)
    EXEC_HALT,             // 停止執行
    EXEC_DEBUG             // 進入除錯模式
} ExecResult;

// 基礎指令執行函數
ExecResult exec_addi(CPUState *cpu);
ExecResult exec_slti(CPUState *cpu);
ExecResult exec_sltiu(CPUState *cpu);
ExecResult exec_xori(CPUState *cpu);
ExecResult exec_ori(CPUState *cpu);
ExecResult exec_andi(CPUState *cpu);
ExecResult exec_slli(CPUState *cpu);
ExecResult exec_srli(CPUState *cpu);
ExecResult exec_srai(CPUState *cpu);
ExecResult exec_add(CPUState *cpu);
ExecResult exec_sub(CPUState *cpu);
ExecResult exec_sll(CPUState *cpu);
ExecResult exec_slt(CPUState *cpu);
ExecResult exec_sltu(CPUState *cpu);
ExecResult exec_xor(CPUState *cpu);
ExecResult exec_srl(CPUState *cpu);
ExecResult exec_sra(CPUState *cpu);
ExecResult exec_or(CPUState *cpu);
ExecResult exec_and(CPUState *cpu);
ExecResult exec_mul(CPUState *cpu);
ExecResult exec_lui(CPUState *cpu);
ExecResult exec_auipc(CPUState *cpu);
ExecResult exec_jal(CPUState *cpu);
ExecResult exec_jalr(CPUState *cpu);
ExecResult exec_branch(CPUState *cpu);
ExecResult exec_load(CPUState *cpu, Memory *mem);
ExecResult exec_store(CPUState *cpu, Memory *mem);

// 系統指令執行函數
ExecResult exec_csr(CPUState *cpu);
ExecResult exec_ecall(CPUState *cpu);
ExecResult exec_ebreak(CPUState *cpu);
ExecResult exec_mret(CPUState *cpu);
ExecResult exec_sret(CPUState *cpu);
ExecResult exec_wfi(CPUState *cpu);

// RV64I 32-bit 指令執行函數
ExecResult exec_addiw(CPUState *cpu);
ExecResult exec_slliw(CPUState *cpu);
ExecResult exec_srliw(CPUState *cpu);
ExecResult exec_sraiw(CPUState *cpu);

// 主執行函數
ExecResult execute_instruction(CPUState *cpu, Memory *mem);

// 輔助函數
bool branch_taken(CPUState *cpu, u8 funct3);
u64 sign_extend(u64 value, u8 bits);
u64 zero_extend(u64 value, u8 bits);

#endif // EXECUTE_H