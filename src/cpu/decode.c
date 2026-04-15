#include "decode.h"
#include <string.h>

// 提取指令欄位
u8 extract_opcode(u32 inst) {
    return inst & 0x7F;
}

u8 extract_rd(u32 inst) {
    return (inst >> 7) & 0x1F;
}

u8 extract_rs1(u32 inst) {
    return (inst >> 15) & 0x1F;
}

u8 extract_rs2(u32 inst) {
    return (inst >> 20) & 0x1F;
}

u8 extract_funct3(u32 inst) {
    return (inst >> 12) & 0x7;
}

u8 extract_funct7(u32 inst) {
    return (inst >> 25) & 0x7F;
}

// 提取立即數
i32 extract_imm_i(u32 inst) {
    i32 imm = (inst >> 20) & 0xFFF;
    // 符號擴展
    if (imm & 0x800) {
        imm |= 0xFFFFF000;
    }
    return imm;
}

i32 extract_imm_s(u32 inst) {
    i32 imm = ((inst >> 7) & 0x1F) | ((inst >> 25) << 5);
    // 符號擴展
    if (imm & 0x800) {
        imm |= 0xFFFFF000;
    }
    return imm;
}

i32 extract_imm_b(u32 inst) {
    i32 imm = ((inst >> 8) & 0xF) << 1 |
              ((inst >> 25) & 0x3F) << 5 |
              ((inst >> 7) & 0x1) << 11 |
              ((inst >> 31) & 0x1) << 12;
    // 符號擴展
    if (imm & 0x1000) {
        imm |= 0xFFFFE000;
    }
    return imm;
}

i32 extract_imm_u(u32 inst) {
    return inst & 0xFFFFF000;  // 高 20 位
}

i32 extract_imm_j(u32 inst) {
    i32 imm = ((inst >> 21) & 0x3FF) << 1 |
              ((inst >> 20) & 0x1) << 11 |
              ((inst >> 12) & 0xFF) << 12 |
              ((inst >> 31) & 0x1) << 20;
    // 符號擴展
    if (imm & 0x100000) {
        imm |= 0xFFE00000;
    }
    return imm;
}

// 提取 imm12 (用於特權指令)
u32 extract_imm12(u32 inst) {
    return (inst >> 20) & 0xFFF;
}

// 判斷指令格式
InstFormat decode_format(u32 inst) {
    u8 opcode = extract_opcode(inst);
    
    switch (opcode) {
        case OP:
            return R_TYPE;
            
        case OP_LOAD:
        case OP_JALR:
        case OP_IMM:
            return I_TYPE;
            
        case OP_STORE:
            return S_TYPE;
            
        case OP_BRANCH:
            return B_TYPE;
            
        case OP_LUI:
        case OP_AUIPC:
            return U_TYPE;
            
        case OP_JAL:
            return J_TYPE;
            
        case OP_SYSTEM:
            // SYSTEM 可以是 I-type (CSR) 或特殊格式
            return I_TYPE;
            
        case OP_MISC_MEM:
        case OP_AMO:
            return I_TYPE;
            
        default:
            return R_TYPE;  // 預設
    }
}

// 解碼指令到 CPU 狀態
void decode_instruction(CPUState *cpu, u32 inst) {
    // 提取基本欄位
    cpu->inst.raw = inst;
    cpu->inst.opcode = extract_opcode(inst);
    cpu->inst.rd = extract_rd(inst);
    cpu->inst.rs1 = extract_rs1(inst);
    cpu->inst.rs2 = extract_rs2(inst);
    cpu->inst.funct3 = extract_funct3(inst);
    cpu->inst.funct7 = extract_funct7(inst);
    
    // 根據格式提取立即數
    InstFormat format = decode_format(inst);
    
    switch (format) {
        case R_TYPE:
            cpu->inst.imm_i = 0;
            cpu->inst.imm_s = 0;
            cpu->inst.imm_b = 0;
            cpu->inst.imm_u = 0;
            cpu->inst.imm_j = 0;
            break;
            
        case I_TYPE:
            cpu->inst.imm_i = extract_imm_i(inst);
            cpu->inst.imm_s = 0;
            cpu->inst.imm_b = 0;
            cpu->inst.imm_u = 0;
            cpu->inst.imm_j = 0;
            break;
            
        case S_TYPE:
            cpu->inst.imm_i = 0;
            cpu->inst.imm_s = extract_imm_s(inst);
            cpu->inst.imm_b = 0;
            cpu->inst.imm_u = 0;
            cpu->inst.imm_j = 0;
            break;
            
        case B_TYPE:
            cpu->inst.imm_i = 0;
            cpu->inst.imm_s = 0;
            cpu->inst.imm_b = extract_imm_b(inst);
            cpu->inst.imm_u = 0;
            cpu->inst.imm_j = 0;
            break;
            
        case U_TYPE:
            cpu->inst.imm_i = 0;
            cpu->inst.imm_s = 0;
            cpu->inst.imm_b = 0;
            cpu->inst.imm_u = extract_imm_u(inst);
            cpu->inst.imm_j = 0;
            break;
            
        case J_TYPE:
            cpu->inst.imm_i = 0;
            cpu->inst.imm_s = 0;
            cpu->inst.imm_b = 0;
            cpu->inst.imm_u = 0;
            cpu->inst.imm_j = extract_imm_j(inst);
            // 調試輸出
            printf("[DEBUG DECODE] J-type: inst=0x%08x, imm_j=%d (0x%08x)\n", 
                   inst, cpu->inst.imm_j, cpu->inst.imm_j);
            break;
    }
    
    DEBUG("Decoded: opcode=0x%02x, rd=%u, rs1=%u, rs2=%u, funct3=0x%x, funct7=0x%x",
          cpu->inst.opcode, cpu->inst.rd, cpu->inst.rs1, cpu->inst.rs2,
          cpu->inst.funct3, cpu->inst.funct7);
    
    // 調試輸出
    if (cpu->inst.opcode == 0xef) { // JAL
        printf("[DEBUG DECODE] JAL: inst=0x%08x, opcode=0x%02x, format=%d, imm_j=%d (0x%08x)\n", 
               inst, cpu->inst.opcode, format, cpu->inst.imm_j, cpu->inst.imm_j);
    }
}

// 檢查指令是否有效
bool is_valid_instruction(u32 inst) {
    u8 opcode = extract_opcode(inst);
    
    // 檢查是否為有效操作碼
    switch (opcode) {
        case OP_LOAD:
        case OP_STORE:
        case OP_IMM:
        case OP:
        case OP_BRANCH:
        case OP_JALR:
        case OP_JAL:
        case OP_LUI:
        case OP_AUIPC:
        case OP_SYSTEM:
        case OP_MISC_MEM:
        case OP_AMO:
            return true;
            
        default:
            return false;
    }
}

// 檢查是否為 CSR 指令
bool is_csr_instruction(u32 inst) {
    u8 opcode = extract_opcode(inst);
    u8 funct3 = extract_funct3(inst);
    
    if (opcode != OP_SYSTEM) return false;
    
    // CSR 指令的 funct3 為 1-7，特權指令的 funct3 為 0
    return (funct3 >= 1 && funct3 <= 7) || funct3 == 0;
}

// 提取 CSR 位址
u16 extract_csr_addr(u32 inst) {
    return (u16)((inst >> 20) & 0xFFF);
}

// 檢查是否為壓縮指令 (C 擴展)
bool is_compressed_instruction(u32 inst) {
    // 壓縮指令的低 2 位不是 11
    return (inst & 0x3) != 0x3;
}