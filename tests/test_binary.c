// 生成測試二進位檔案的程式
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

// RISC-V 64 指令編碼函數
uint32_t encode_i_type(uint8_t opcode, uint8_t rd, uint8_t funct3, uint8_t rs1, int32_t imm) {
    return ((imm & 0xFFF) << 20) | (rs1 << 15) | (funct3 << 12) | (rd << 7) | opcode;
}

uint32_t encode_r_type(uint8_t opcode, uint8_t rd, uint8_t funct3, uint8_t rs1, uint8_t rs2, uint8_t funct7) {
    return (funct7 << 25) | (rs2 << 20) | (rs1 << 15) | (funct3 << 12) | (rd << 7) | opcode;
}

uint32_t encode_u_type(uint8_t opcode, uint8_t rd, int32_t imm) {
    return (imm & 0xFFFFF000) | (rd << 7) | opcode;
}

int main() {
    // 建立測試二進位檔案
    FILE *fp = fopen("test.bin", "wb");
    if (!fp) {
        perror("Failed to open test.bin");
        return 1;
    }
    
    // 測試指令序列
    uint32_t instructions[] = {
        // 1. addi x1, x0, 42  (x1 = 42)
        encode_i_type(0x13, 1, 0, 0, 42),  // OPCODE_OP_IMM
        
        // 2. addi x2, x0, 100 (x2 = 100)
        encode_i_type(0x13, 2, 0, 0, 100),
        
        // 3. add x3, x1, x2    (x3 = 142)
        encode_r_type(0x33, 3, 0, 1, 2, 0),  // OPCODE_OP, ADD
        
        // 4. lui x4, 0x12345   (x4 = 0x12345000)
        encode_u_type(0x37, 4, 0x12345000),  // OPCODE_LUI
        
        // 5. auipc x5, 0x1000  (x5 = PC + 0x1000)
        encode_u_type(0x17, 5, 0x1000),      // OPCODE_AUIPC
        
        // 6. sd x3, 0(x0)      (mem[0] = x3)
        // S-type: imm[11:5]=0, imm[4:0]=0, rs1=0, funct3=3, rs2=3, opcode=0x23
        0x00303023,  // 手動編碼
        
        // 7. ld x6, 0(x0)      (x6 = mem[0])
        // I-type: imm=0, rs1=0, funct3=3, rd=6, opcode=0x03
        0x00003303,  // 手動編碼
        
        // 8. beq x3, x6, +8    (if x3 == x6, skip next instruction)
        // B-type: imm=8, rs1=3, funct3=0, rs2=6, opcode=0x63
        0x00618263,  // 手動編碼
        
        // 9. addi x7, x0, 1    (錯誤標誌，不應該執行)
        encode_i_type(0x13, 7, 0, 0, 1),
        
        // 10. addi x7, x0, 0   (成功標誌)
        encode_i_type(0x13, 7, 0, 0, 0),
        
        // 11. jal x8, +4       (跳躍到下一條指令)
        // J-type: imm=4, rd=8, opcode=0x6f
        0x0040046f,  // 手動編碼
        
        // 12. addi x9, x0, 1   (不應該執行)
        encode_i_type(0x13, 9, 0, 0, 1),
        
        // 13. ebreak           (觸發斷點，停止執行)
        // SYSTEM: imm=1, rs1=0, funct3=0, rd=0, opcode=0x73
        0x00100073,
    };
    
    // 寫入指令
    size_t count = sizeof(instructions) / sizeof(instructions[0]);
    size_t written = fwrite(instructions, sizeof(uint32_t), count, fp);
    
    if (written != count) {
        perror("Failed to write instructions");
        fclose(fp);
        return 1;
    }
    
    fclose(fp);
    
    printf("Generated test.bin with %zu instructions\n", count);
    printf("Instruction addresses (assuming PC starts at 0x80000000):\n");
    for (size_t i = 0; i < count; i++) {
        printf("  0x%08lx: 0x%08x\n", 0x80000000 + i * 4, instructions[i]);
    }
    
    return 0;
}