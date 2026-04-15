#ifndef DECODE_H
#define DECODE_H

#include "../../include/common.h"
#include "cpu.h"

// RISC-V 指令格式
typedef enum {
    R_TYPE,  // 暫存器-暫存器
    I_TYPE,  // 立即數
    S_TYPE,  // 儲存
    B_TYPE,  // 分支
    U_TYPE,  // 上層立即數
    J_TYPE   // 跳躍
} InstFormat;

// RV64I 操作碼 (opcode)
#define OP_LOAD     0x03
#define OP_STORE    0x23
#define OP_IMM      0x13
#define OP_IMM_32   0x1b  // RV64I 32-bit immediate instructions
#define OP          0x33
#define OP_32       0x3b  // RV64I 32-bit register instructions
#define OP_BRANCH   0x63
#define OP_JALR     0x67
#define OP_JAL      0x6F
#define OP_LUI      0x37
#define OP_AUIPC    0x17
#define OP_SYSTEM   0x73
#define OP_MISC_MEM 0x0F
#define OP_AMO      0x2F

// 功能碼 (funct3)
#define F3_ADD_SUB  0x0
#define F3_SLL      0x1
#define F3_SLT      0x2
#define F3_SLTU     0x3
#define F3_XOR      0x4
#define F3_SRL_SRA  0x5
#define F3_OR       0x6
#define F3_AND      0x7

#define F3_ADDI     0x0
#define F3_SLTI     0x2
#define F3_SLTIU    0x3
#define F3_XORI     0x4
#define F3_ORI      0x6
#define F3_ANDI     0x7
#define F3_SLLI     0x1
#define F3_SRLI_SRAI 0x5

#define F3_LB       0x0
#define F3_LH       0x1
#define F3_LW       0x2
#define F3_LD       0x3
#define F3_LBU      0x4
#define F3_LHU      0x5
#define F3_LWU      0x6

#define F3_SB       0x0
#define F3_SH       0x1
#define F3_SW       0x2
#define F3_SD       0x3

#define F3_BEQ      0x0
#define F3_BNE      0x1
#define F3_BLT      0x4
#define F3_BGE      0x5
#define F3_BLTU     0x6
#define F3_BGEU     0x7

// CSR 指令
#define F3_CSRRW    0x1
#define F3_CSRRS    0x2
#define F3_CSRRC    0x3
#define F3_CSRRWI   0x5
#define F3_CSRRSI   0x6
#define F3_CSRRCI   0x7
#define F3_PRIV     0x0

// 功能碼 (funct7)
#define F7_ADD      0x00
#define F7_SUB      0x20
#define F7_SRL      0x00
#define F7_SRA      0x20
#define F7_SRLI     0x00
#define F7_SRAI     0x20

// 特權指令立即數
#define IMM_ECALL   0x000
#define IMM_EBREAK  0x001
#define IMM_SRET    0x102
#define IMM_MRET    0x302
#define IMM_WFI     0x105

// 指令解碼函數
InstFormat decode_format(u32 inst);
void decode_instruction(CPUState *cpu, u32 inst);

// 立即數提取函數
i32 extract_imm_i(u32 inst);
i32 extract_imm_s(u32 inst);
i32 extract_imm_b(u32 inst);
i32 extract_imm_u(u32 inst);
i32 extract_imm_j(u32 inst);

// 指令欄位提取
u8 extract_rd(u32 inst);
u8 extract_rs1(u32 inst);
u8 extract_rs2(u32 inst);
u8 extract_funct3(u32 inst);
u8 extract_funct7(u32 inst);
u8 extract_opcode(u32 inst);
u32 extract_imm12(u32 inst);  // 用於特權指令

// 指令驗證
bool is_valid_instruction(u32 inst);
bool is_compressed_instruction(u32 inst);

// CSR 相關
bool is_csr_instruction(u32 inst);
u16 extract_csr_addr(u32 inst);

#endif // DECODE_H