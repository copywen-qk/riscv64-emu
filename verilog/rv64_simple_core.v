// 極簡的 RISC-V 64 單週期處理器
// 用於 DiffTest 參考模型

module rv64_simple_core (
    input wire clk,
    input wire reset,
    input wire [63:0] inst,          // 指令輸入
    input wire [63:0] mem_rdata,     // 記憶體讀取資料
    output reg [63:0] pc,            // 程式計數器
    output reg [63:0] mem_addr,      // 記憶體位址
    output reg [63:0] mem_wdata,     // 記憶體寫入資料
    output reg mem_write,            // 記憶體寫入使能
    output reg [2:0] mem_size,       // 記憶體存取大小 (1,2,4,8 bytes)
    output reg [31:0] regs[0:31],    // 32 個通用暫存器 (為了簡化，使用 32-bit)
    output reg [63:0] csr_mcycle,    // 週期計數器
    output reg diff_valid            // DiffTest 資料有效
);

// 指令欄位定義
wire [6:0] opcode = inst[6:0];
wire [4:0] rd = inst[11:7];
wire [2:0] funct3 = inst[14:12];
wire [4:0] rs1 = inst[19:15];
wire [4:0] rs2 = inst[24:20];
wire [6:0] funct7 = inst[31:25];

// 立即數提取
wire [11:0] imm_i = inst[31:20];
wire [11:0] imm_s = {inst[31:25], inst[11:7]};
wire [12:0] imm_b = {inst[31], inst[7], inst[30:25], inst[11:8], 1'b0};
wire [19:0] imm_u = inst[31:12];
wire [20:0] imm_j = {inst[31], inst[19:12], inst[20], inst[30:21], 1'b0};

// 暫存器讀取值
reg [63:0] rs1_val;
reg [63:0] rs2_val;

// 執行結果
reg [63:0] result;
reg [63:0] next_pc;
reg branch_taken;

// 狀態機
typedef enum logic [1:0] {
    STATE_FETCH,
    STATE_EXECUTE,
    STATE_MEMORY,
    STATE_WRITEBACK
} state_t;

state_t state;

// 初始化
initial begin
    pc = 64'h80000000;
    mem_addr = 64'h0;
    mem_wdata = 64'h0;
    mem_write = 1'b0;
    mem_size = 3'b0;
    csr_mcycle = 64'h0;
    diff_valid = 1'b0;
    state = STATE_FETCH;
    
    for (int i = 0; i < 32; i = i + 1) begin
        regs[i] = 32'h0;
    end
end

// 主時鐘邏輯
always @(posedge clk) begin
    if (reset) begin
        pc <= 64'h80000000;
        mem_addr <= 64'h0;
        mem_wdata <= 64'h0;
        mem_write <= 1'b0;
        mem_size <= 3'b0;
        csr_mcycle <= 64'h0;
        diff_valid <= 1'b0;
        state <= STATE_FETCH;
        
        for (int i = 0; i < 32; i = i + 1) begin
            regs[i] <= 32'h0;
        end
    end else begin
        csr_mcycle <= csr_mcycle + 1;
        
        case (state)
            STATE_FETCH: begin
                // 提取指令
                mem_addr <= pc;
                mem_write <= 1'b0;
                mem_size <= 3'b100;  // 4 bytes
                state <= STATE_EXECUTE;
                diff_valid <= 1'b0;
            end
            
            STATE_EXECUTE: begin
                // 讀取暫存器值
                rs1_val <= (rs1 == 0) ? 64'h0 : {32'h0, regs[rs1]};
                rs2_val <= (rs2 == 0) ? 64'h0 : {32'h0, regs[rs2]};
                
                // 指令解碼與執行
                case (opcode)
                    // OP-IMM (addi)
                    7'b0010011: begin
                        if (funct3 == 3'b000) begin
                            // addi
                            result <= rs1_val + {{52{imm_i[11]}}, imm_i};
                            next_pc <= pc + 4;
                            branch_taken <= 1'b0;
                        end
                    end
                    
                    // OP (add)
                    7'b0110011: begin
                        if (funct3 == 3'b000 && funct7 == 7'b0000000) begin
                            // add
                            result <= rs1_val + rs2_val;
                            next_pc <= pc + 4;
                            branch_taken <= 1'b0;
                        end
                    end
                    
                    // LUI
                    7'b0110111: begin
                        result <= {imm_u, 12'h0};
                        next_pc <= pc + 4;
                        branch_taken <= 1'b0;
                    end
                    
                    // AUIPC
                    7'b0010111: begin
                        result <= pc + {imm_u, 12'h0};
                        next_pc <= pc + 4;
                        branch_taken <= 1'b0;
                    end
                    
                    // JAL
                    7'b1101111: begin
                        result <= pc + 4;
                        next_pc <= pc + {{43{imm_j[20]}}, imm_j};
                        branch_taken <= 1'b1;
                    end
                    
                    // JALR
                    7'b1100111: begin
                        if (funct3 == 3'b000) begin
                            result <= pc + 4;
                            next_pc <= (rs1_val + {{52{imm_i[11]}}, imm_i}) & ~64'h1;
                            branch_taken <= 1'b1;
                        end
                    end
                    
                    // BRANCH
                    7'b1100011: begin
                        case (funct3)
                            3'b000: branch_taken <= (rs1_val == rs2_val);  // beq
                            3'b001: branch_taken <= (rs1_val != rs2_val);  // bne
                            3'b100: branch_taken <= ($signed(rs1_val) < $signed(rs2_val));  // blt
                            3'b101: branch_taken <= ($signed(rs1_val) >= $signed(rs2_val)); // bge
                            3'b110: branch_taken <= (rs1_val < rs2_val);   // bltu
                            3'b111: branch_taken <= (rs1_val >= rs2_val);  // bgeu
                            default: branch_taken <= 1'b0;
                        endcase
                        result <= 64'h0;
                        next_pc <= branch_taken ? (pc + {{51{imm_b[12]}}, imm_b}) : (pc + 4);
                    end
                    
                    // LOAD/STORE (簡化版本)
                    7'b0000011, 7'b0100011: begin
                        result <= 64'h0;
                        next_pc <= pc + 4;
                        branch_taken <= 1'b0;
                        state <= STATE_MEMORY;
                    end
                    
                    // SYSTEM (ecall/ebreak)
                    7'b1110011: begin
                        result <= 64'h0;
                        next_pc <= pc + 4;
                        branch_taken <= 1'b0;
                    end
                    
                    default: begin
                        result <= 64'h0;
                        next_pc <= pc + 4;
                        branch_taken <= 1'b0;
                    end
                endcase
                
                if (opcode != 7'b0000011 && opcode != 7'b0100011) begin
                    state <= STATE_WRITEBACK;
                end
            end
            
            STATE_MEMORY: begin
                // 記憶體存取 (簡化)
                if (opcode == 7'b0000011) begin  // LOAD
                    // 載入指令
                    result <= mem_rdata;
                end else if (opcode == 7'b0100011) begin  // STORE
                    // 儲存指令
                    mem_wdata <= rs2_val;
                    mem_write <= 1'b1;
                    mem_addr <= rs1_val + {{52{imm_s[11]}}, imm_s};
                    case (funct3)
                        3'b000: mem_size <= 3'b001;  // sb
                        3'b001: mem_size <= 3'b010;  // sh
                        3'b010: mem_size <= 3'b100;  // sw
                        3'b011: mem_size <= 3'b111;  // sd
                        default: mem_size <= 3'b000;
                    endcase
                end
                state <= STATE_WRITEBACK;
            end
            
            STATE_WRITEBACK: begin
                // 寫回暫存器
                if (rd != 0 && opcode != 7'b0100011) begin  // 不寫入 x0，且不是 store 指令
                    regs[rd] <= result[31:0];
                end
                
                // 更新 PC
                pc <= next_pc;
                
                // 重置記憶體控制信號
                mem_write <= 1'b0;
                mem_size <= 3'b0;
                
                // 設置 DiffTest 有效信號
                diff_valid <= 1'b1;
                
                // 回到提取狀態
                state <= STATE_FETCH;
            end
        endcase
    end
end

// 組合邏輯：指令提取
assign inst = (state == STATE_FETCH) ? mem_rdata : 64'h0;

endmodule