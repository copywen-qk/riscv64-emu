#include <stdio.h>
#include <stdint.h>

// 簡單的測試來理解 mret 指令
int main() {
    // mret 指令編碼: 0x30200073
    uint32_t mret_inst = 0x30200073;
    
    printf("mret instruction encoding: 0x%08x\n", mret_inst);
    printf("opcode: 0x%02x\n", mret_inst & 0x7F);
    printf("funct3: 0x%01x\n", (mret_inst >> 12) & 0x7);
    printf("imm12: 0x%03x\n", (mret_inst >> 20) & 0xFFF);
    
    // 檢查是否匹配 SYSTEM 操作碼 (0x73)
    if ((mret_inst & 0x7F) == 0x73) {
        printf("This is a SYSTEM instruction\n");
        
        // 檢查是否為特權指令 (funct3 == 0)
        if (((mret_inst >> 12) & 0x7) == 0) {
            printf("This is a privileged instruction\n");
            
            // 檢查 imm12 值
            uint32_t imm12 = (mret_inst >> 20) & 0xFFF;
            if (imm12 == 0x302) {
                printf("This is MRET instruction\n");
            }
        }
    }
    
    return 0;
}