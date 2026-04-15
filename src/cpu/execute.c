#include "execute.h"
#include "decode.h"
#include "../memory/memory.h"
#include <string.h>

// 符號擴展
u64 sign_extend(u64 value, u8 bits) {
    if (bits >= 64) return value;

    u64 mask = 1ULL << (bits - 1);
    if (value & mask) {
        // 設置高位為 1
        u64 sign_ext = ~((1ULL << bits) - 1);
        return value | sign_ext;
    }
    return value;
}

// 零擴展
u64 zero_extend(u64 value, u8 bits) {
    if (bits >= 64) return value;
    return value & ((1ULL << bits) - 1);
}

// 判斷分支是否成立
bool branch_taken(CPUState *cpu, u8 funct3) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);

    switch (funct3) {
        case F3_BEQ:  // beq
            return rs1_val == rs2_val;
        case F3_BNE:  // bne
            return rs1_val != rs2_val;
        case F3_BLT:  // blt
            return (i64)rs1_val < (i64)rs2_val;
        case F3_BGE:  // bge
            return (i64)rs1_val >= (i64)rs2_val;
        case F3_BLTU: // bltu
            return rs1_val < rs2_val;
        case F3_BGEU: // bgeu
            return rs1_val >= rs2_val;
        default:
            return false;
    }
}

// ============================================
// 基礎指令實作
// ============================================

// ADDI: 立即數加法
ExecResult exec_addi(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    i64 imm = (i64)cpu->inst.imm_i;
    u64 result = rs1_val + imm;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// ADD: 加法
ExecResult exec_add(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u64 result = rs1_val + rs2_val;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SUB: 減法
ExecResult exec_sub(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u64 result = rs1_val - rs2_val;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// LUI: 載入高位立即數
ExecResult exec_lui(CPUState *cpu) {
    i64 imm = (i64)cpu->inst.imm_u;
    u64 result = imm;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// AUIPC: 加上 PC 的高位立即數
ExecResult exec_auipc(CPUState *cpu) {
    i64 imm = (i64)cpu->inst.imm_u;
    u64 result = cpu->last_pc + imm;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// JAL: 跳躍並連結
ExecResult exec_jal(CPUState *cpu) {
    // 直接從原始指令計算立即數
    u32 inst = cpu->inst.raw;
    i32 imm_j = ((inst >> 21) & 0x3FF) << 1 |
                ((inst >> 20) & 0x1) << 11 |
                ((inst >> 12) & 0xFF) << 12 |
                ((inst >> 31) & 0x1) << 20;
    // 符號擴展
    if (imm_j & 0x100000) {
        imm_j |= 0xFFE00000;
    }
    
    i64 imm = (i64)imm_j;
    u64 target = cpu->last_pc + imm;
    u64 return_addr = cpu->last_pc + 4;

    cpu_write_gpr(cpu, cpu->inst.rd, return_addr);
    cpu->next_pc = target;

    // 調試輸出
    printf("[DEBUG] JAL: last_pc=0x%016lx, imm=%ld (0x%016lx), target=0x%016lx\n", 
           cpu->last_pc, imm, (u64)imm, target);
    printf("[DEBUG] JAL: inst.imm_j=%d (0x%08x), recalculated imm_j=%d (0x%08x)\n", 
           cpu->inst.imm_j, (u32)cpu->inst.imm_j, imm_j, (u32)imm_j);

    return EXEC_OK;
}

// JALR: 跳躍並連結暫存器
ExecResult exec_jalr(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    i64 imm = (i64)cpu->inst.imm_i;
    u64 target = (rs1_val + imm) & ~1ULL;  // 清除最低位
    u64 return_addr = cpu->last_pc + 4;

    cpu_write_gpr(cpu, cpu->inst.rd, return_addr);
    cpu->next_pc = target;

    return EXEC_OK;
}

// 分支指令
ExecResult exec_branch(CPUState *cpu) {
    if (branch_taken(cpu, cpu->inst.funct3)) {
        i64 imm = (i64)cpu->inst.imm_b;
        cpu->next_pc = cpu->last_pc + imm;
    } else {
        cpu->next_pc = cpu->last_pc + 4;
    }
    return EXEC_OK;
}

// 載入指令
ExecResult exec_load(CPUState *cpu, Memory *mem) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    i64 imm = (i64)cpu->inst.imm_i;
    u64 addr = rs1_val + imm;

    u64 value = 0;
    MemoryError mem_result;

    switch (cpu->inst.funct3) {
        case F3_LB:  // lb
            u8 byte_val;
            mem_result = paddr_read8(mem, addr, &byte_val);
            value = sign_extend(byte_val, 8);
            break;
        case F3_LH:  // lh
            u16 half_val;
            mem_result = paddr_read16(mem, addr, &half_val);
            value = sign_extend(half_val, 16);
            break;
        case F3_LW:  // lw
            u32 word_val;
            mem_result = paddr_read32(mem, addr, &word_val);
            value = sign_extend(word_val, 32);
            break;
        case F3_LD:  // ld
            mem_result = paddr_read64(mem, addr, &value);
            break;
        case F3_LBU: // lbu
            u8 ubyte_val;
            mem_result = paddr_read8(mem, addr, &ubyte_val);
            value = zero_extend(ubyte_val, 8);
            break;
        case F3_LHU: // lhu
            u16 uhalf_val;
            mem_result = paddr_read16(mem, addr, &uhalf_val);
            value = zero_extend(uhalf_val, 16);
            break;
        case F3_LWU: // lwu
            u32 uword_val;
            mem_result = paddr_read32(mem, addr, &uword_val);
            value = zero_extend(uword_val, 32);
            break;
        default:
            return EXEC_ILLEGAL_INST;
    }

    if (mem_result != MEM_OK) {
        return EXEC_MEM_ERROR;
    }

    cpu_write_gpr(cpu, cpu->inst.rd, value);
    return EXEC_OK;
}

// 儲存指令
ExecResult exec_store(CPUState *cpu, Memory *mem) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    i64 imm = (i64)cpu->inst.imm_s;
    u64 addr = rs1_val + imm;

    MemoryError mem_result;

    switch (cpu->inst.funct3) {
        case F3_SB:  // sb
            mem_result = paddr_write8(mem, addr, (u8)rs2_val);
            break;
        case F3_SH:  // sh
            mem_result = paddr_write16(mem, addr, (u16)rs2_val);
            break;
        case F3_SW:  // sw
            mem_result = paddr_write32(mem, addr, (u32)rs2_val);
            break;
        case F3_SD:  // sd
            mem_result = paddr_write64(mem, addr, rs2_val);
            break;
        default:
            return EXEC_ILLEGAL_INST;
    }

    if (mem_result != MEM_OK) {
        return EXEC_MEM_ERROR;
    }

    return EXEC_OK;
}

// ============================================
// 系統指令實作 (CSR 和特權指令)
// ============================================

// CSR 指令
ExecResult exec_csr(CPUState *cpu) {
    u16 csr_addr = (u16)(cpu->inst.imm_i & 0xFFF);
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 csr_value;

    // 調試輸出
    printf("[DEBUG] CSR write: addr=0x%03x, value=0x%016lx, rs1_val=0x%016lx\n", 
           csr_addr, rs1_val, rs1_val);

    switch (cpu->inst.funct3) {
        case F3_CSRRW:  // csrrw
            csr_value = cpu_csrrw(cpu, csr_addr, rs1_val);
            break;
        case F3_CSRRS:  // csrrs
            csr_value = cpu_csrrs(cpu, csr_addr, rs1_val);
            break;
        case F3_CSRRC:  // csrrc
            csr_value = cpu_csrrc(cpu, csr_addr, rs1_val);
            break;
        case F3_CSRRWI: // csrrwi
            csr_value = cpu_csrrw(cpu, csr_addr, cpu->inst.rs1);  // rs1 作為立即數
            break;
        case F3_CSRRSI: // csrrsi
            csr_value = cpu_csrrs(cpu, csr_addr, cpu->inst.rs1);
            break;
        case F3_CSRRCI: // csrrci
            csr_value = cpu_csrrc(cpu, csr_addr, cpu->inst.rs1);
            break;
        default:
            return EXEC_ILLEGAL_INST;
    }

    if (cpu->inst.rd != 0) {
        cpu_write_gpr(cpu, cpu->inst.rd, csr_value);
    }

    return EXEC_OK;
}

// ECALL 指令
ExecResult exec_ecall(CPUState *cpu) {
    cpu_execute_ecall(cpu);
    return EXEC_OK;
}

// EBREAK 指令
ExecResult exec_ebreak(CPUState *cpu) {
    cpu_execute_ebreak(cpu);
    return EXEC_OK;
}

// MRET 指令
ExecResult exec_mret(CPUState *cpu) {
    cpu_execute_mret(cpu);
    return EXEC_OK;
}

// SRET 指令
ExecResult exec_sret(CPUState *cpu) {
    cpu_execute_sret(cpu);
    return EXEC_OK;
}

// WFI 指令
ExecResult exec_wfi(CPUState *cpu) {
    cpu_execute_wfi(cpu);
    return EXEC_OK;
}

// ============================================
// 主執行函數
// ============================================

// 執行單個指令
ExecResult execute_instruction(CPUState *cpu, Memory *mem) {
    u8 opcode = cpu->inst.opcode;
    u8 funct3 = cpu->inst.funct3;
    u8 funct7 = cpu->inst.funct7;

    switch (opcode) {
        // OP-IMM
        case OP_IMM:
            switch (funct3) {
                case F3_ADDI:  return exec_addi(cpu);
                case F3_SLTI:  return exec_slti(cpu);
                case F3_SLTIU: return exec_sltiu(cpu);
                case F3_XORI:  return exec_xori(cpu);
                case F3_ORI:   return exec_ori(cpu);
                case F3_ANDI:  return exec_andi(cpu);
                case F3_SLLI:  return exec_slli(cpu);
                case F3_SRLI_SRAI:
                    if ((cpu->inst.raw >> 25) == 0x00) {
                        return exec_srli(cpu);
                    } else if ((cpu->inst.raw >> 25) == 0x20) {
                        return exec_srai(cpu);
                    }
                    break;
                default:
                    WARN("Unimplemented OP-IMM funct3: 0x%02x", funct3);
                    return EXEC_ILLEGAL_INST;
            }
            break;

        // OP
        case OP:
            switch (funct3) {
                case F3_ADD_SUB:
                    if (funct7 == F7_ADD) {
                        return exec_add(cpu);
                    } else if (funct7 == F7_SUB) {
                        return exec_sub(cpu);
                    } else if (funct7 == 0x01) {  // MUL
                        return exec_mul(cpu);
                    }
                    break;
                case F3_SLL:
                    return exec_sll(cpu);
                case F3_SLT:
                    return exec_slt(cpu);
                case F3_SLTU:
                    return exec_sltu(cpu);
                case F3_XOR:
                    return exec_xor(cpu);
                case F3_SRL_SRA:
                    if (funct7 == F7_SRL) {
                        return exec_srl(cpu);
                    } else if (funct7 == F7_SRA) {
                        return exec_sra(cpu);
                    }
                    break;
                case F3_OR:
                    return exec_or(cpu);
                case F3_AND:
                    return exec_and(cpu);
                default:
                    WARN("Unimplemented OP funct3: 0x%02x", funct3);
                    return EXEC_ILLEGAL_INST;
            }
            break;

        // OP-IMM-32 (RV64I 32-bit immediate instructions)
        case OP_IMM_32:
            switch (funct3) {
                case F3_ADDI:  // ADDIW
                    return exec_addiw(cpu);
                case F3_SLLI:  // SLLIW
                    return exec_slliw(cpu);
                case F3_SRLI_SRAI:  // SRLIW/SRAIW
                    if ((cpu->inst.raw >> 25) == 0x00) {
                        return exec_srliw(cpu);
                    } else if ((cpu->inst.raw >> 25) == 0x20) {
                        return exec_sraiw(cpu);
                    }
                    break;
                default:
                    WARN("Unimplemented OP-IMM-32 funct3: 0x%02x", funct3);
                    return EXEC_ILLEGAL_INST;
            }
            break;

        // OP (已包含 M 擴展)
        // 在 OP 的 switch 語句中處理

        // LUI
        case OP_LUI:
            return exec_lui(cpu);

        // AUIPC
        case OP_AUIPC:
            return exec_auipc(cpu);

        // JAL
        case OP_JAL:
            return exec_jal(cpu);

        // JALR
        case OP_JALR:
            return exec_jalr(cpu);

        // BRANCH
        case OP_BRANCH:
            return exec_branch(cpu);

        // LOAD
        case OP_LOAD:
            return exec_load(cpu, mem);

        // STORE
        case OP_STORE:
            return exec_store(cpu, mem);

        // SYSTEM
        case OP_SYSTEM:
            if (funct3 == F3_PRIV) {
                // 特權指令
                u32 imm12 = (cpu->inst.raw >> 20) & 0xFFF;
                switch (imm12) {
                    case 0x000: // ECALL
                        return exec_ecall(cpu);
                    case 0x001: // EBREAK
                        return exec_ebreak(cpu);
                    case 0x302: // MRET
                        return exec_mret(cpu);
                    case 0x102: // SRET
                        return exec_sret(cpu);
                    case 0x105: // WFI
                        return exec_wfi(cpu);
                    default:
                        WARN("Unimplemented SYSTEM imm12: 0x%03x", imm12);
                        return EXEC_ILLEGAL_INST;
                }
            } else {
                // CSR 指令
                return exec_csr(cpu);
            }

        // MISC-MEM (FENCE, FENCE.I) - 簡化
        case OP_MISC_MEM:
            return EXEC_OK;  // 什麼都不做

        // AMO (Atomic Memory Operations) - 未實作
        case OP_AMO:
            WARN("AMO instructions not implemented");
            return EXEC_ILLEGAL_INST;

        default:
            WARN("Unknown opcode: 0x%02x", opcode);
            return EXEC_ILLEGAL_INST;
    }

    return EXEC_ILLEGAL_INST;
}

// ============================================
// 新增指令實作
// ============================================

// SLTI: 小於立即數 (有符號)
ExecResult exec_slti(CPUState *cpu) {
    i64 rs1_val = (i64)cpu_read_gpr(cpu, cpu->inst.rs1);
    i64 imm = (i64)cpu->inst.imm_i;
    u64 result = (rs1_val < imm) ? 1 : 0;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SLTIU: 小於立即數 (無符號)
ExecResult exec_sltiu(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 imm = (u64)cpu->inst.imm_i;
    u64 result = (rs1_val < imm) ? 1 : 0;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// XORI: 異或立即數
ExecResult exec_xori(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 imm = (u64)cpu->inst.imm_i;
    u64 result = rs1_val ^ imm;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// ORI: 或立即數
ExecResult exec_ori(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 imm = (u64)cpu->inst.imm_i;
    u64 result = rs1_val | imm;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// ANDI: 與立即數
ExecResult exec_andi(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 imm = (u64)cpu->inst.imm_i;
    u64 result = rs1_val & imm;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SLLI: 邏輯左移立即數
ExecResult exec_slli(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u8 shamt = cpu->inst.rs2;  // 在 I-type 中,rs2 欄位存放移位量
    u64 result = rs1_val << shamt;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SRLI: 邏輯右移立即數
ExecResult exec_srli(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u8 shamt = cpu->inst.rs2;  // 在 I-type 中,rs2 欄位存放移位量
    u64 result = rs1_val >> shamt;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SRAI: 算術右移立即數
ExecResult exec_srai(CPUState *cpu) {
    i64 rs1_val = (i64)cpu_read_gpr(cpu, cpu->inst.rs1);
    u8 shamt = cpu->inst.rs2;  // 在 I-type 中,rs2 欄位存放移位量
    i64 result = rs1_val >> shamt;

    cpu_write_gpr(cpu, cpu->inst.rd, (u64)result);
    return EXEC_OK;
}

// SLL: 邏輯左移
ExecResult exec_sll(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u8 shamt = rs2_val & 0x3F;  // 只取低 6 位元
    u64 result = rs1_val << shamt;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SLT: 小於 (有符號)
ExecResult exec_slt(CPUState *cpu) {
    i64 rs1_val = (i64)cpu_read_gpr(cpu, cpu->inst.rs1);
    i64 rs2_val = (i64)cpu_read_gpr(cpu, cpu->inst.rs2);
    u64 result = (rs1_val < rs2_val) ? 1 : 0;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SLTU: 小於 (無符號)
ExecResult exec_sltu(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u64 result = (rs1_val < rs2_val) ? 1 : 0;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// XOR: 異或
ExecResult exec_xor(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u64 result = rs1_val ^ rs2_val;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SRL: 邏輯右移
ExecResult exec_srl(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u8 shamt = rs2_val & 0x3F;  // 只取低 6 位元
    u64 result = rs1_val >> shamt;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SRA: 算術右移
ExecResult exec_sra(CPUState *cpu) {
    i64 rs1_val = (i64)cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u8 shamt = rs2_val & 0x3F;  // 只取低 6 位元
    i64 result = rs1_val >> shamt;

    cpu_write_gpr(cpu, cpu->inst.rd, (u64)result);
    return EXEC_OK;
}

// OR: 或
ExecResult exec_or(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u64 result = rs1_val | rs2_val;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// AND: 與
ExecResult exec_and(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u64 result = rs1_val & rs2_val;

    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// MUL: 乘法 (簡化版本，只回傳低 64 位元)
ExecResult exec_mul(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u64 rs2_val = cpu_read_gpr(cpu, cpu->inst.rs2);
    u64 result = rs1_val * rs2_val;
    
    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// ============================================
// RV64I 32-bit 指令實作
// ============================================

// ADDIW: 32-bit 立即數加法，結果符號擴展到 64 位元
ExecResult exec_addiw(CPUState *cpu) {
    i64 rs1_val = (i64)cpu_read_gpr(cpu, cpu->inst.rs1);
    i64 imm = (i64)cpu->inst.imm_i;
    i64 result_32 = (i32)(rs1_val + imm);  // 32-bit 加法
    u64 result = (u64)result_32;           // 符號擴展到 64 位元
    
    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SLLIW: 32-bit 邏輯左移立即數，結果符號擴展到 64 位元
ExecResult exec_slliw(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u8 shamt = cpu->inst.rs2 & 0x1F;  // 只取低 5 位元 (0-31)
    i64 result_32 = (i32)((u32)rs1_val << shamt);  // 32-bit 左移
    u64 result = (u64)result_32;                   // 符號擴展到 64 位元
    
    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SRLIW: 32-bit 邏輯右移立即數，結果符號擴展到 64 位元
ExecResult exec_srliw(CPUState *cpu) {
    u64 rs1_val = cpu_read_gpr(cpu, cpu->inst.rs1);
    u8 shamt = cpu->inst.rs2 & 0x1F;  // 只取低 5 位元 (0-31)
    i64 result_32 = (i32)((u32)rs1_val >> shamt);  // 32-bit 邏輯右移
    u64 result = (u64)result_32;                   // 符號擴展到 64 位元
    
    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}

// SRAIW: 32-bit 算術右移立即數，結果符號擴展到 64 位元
ExecResult exec_sraiw(CPUState *cpu) {
    i64 rs1_val = (i64)cpu_read_gpr(cpu, cpu->inst.rs1);
    u8 shamt = cpu->inst.rs2 & 0x1F;  // 只取低 5 位元 (0-31)
    i64 result_32 = (i32)rs1_val >> shamt;  // 32-bit 算術右移
    u64 result = (u64)result_32;            // 符號擴展到 64 位元
    
    cpu_write_gpr(cpu, cpu->inst.rd, result);
    return EXEC_OK;
}