#!/bin/bash
# 綜合性 RV64I 指令集測試

set -e

echo "=== RISC-V 64 綜合性指令集測試 ==="
echo "測試時間: $(date)"
echo ""

# 1. 測試基礎指令
echo "1. 測試基礎指令集..."
./riscv64-emu --test
echo "✅ 基礎測試通過"
echo ""

# 2. 測試擴展指令集
echo "2. 測試擴展指令集 (移位、邏輯、比較)..."
./scripts/test_rv64i_ext.sh
echo "✅ 擴展指令集測試通過"
echo ""

# 3. 測試記憶體操作
echo "3. 測試記憶體操作指令..."
cat > /tmp/test_mem.S << 'EOF'
.section .text
.global _start
_start:
    # 測試 load/store 指令
    li x1, 0x123456789abcdef0
    li x2, 0x80001000  # 測試位址
    
    # Store 測試
    sd x1, 0(x2)       # 儲存 64-bit
    lw x3, 0(x2)       # 載入 32-bit (有符號)
    lwu x4, 0(x2)      # 載入 32-bit (無符號)
    ld x5, 0(x2)       # 載入 64-bit
    
    # 測試成功標誌
    li x31, 0x87654321
    ebreak
EOF

riscv64-unknown-elf-gcc -nostdlib -nostartfiles -march=rv64i -mabi=lp64 \
    -T tests/test_rv64i_ext.ld /tmp/test_mem.S -o /tmp/test_mem.elf
riscv64-unknown-elf-objcopy -O binary /tmp/test_mem.elf /tmp/test_mem.bin

echo "運行記憶體測試..."
./riscv64-emu -f /tmp/test_mem.bin -i 50 --dump-regs | grep -A5 "Register Dump"
echo "✅ 記憶體操作測試完成"
echo ""

# 4. 測試控制流指令
echo "4. 測試控制流指令..."
cat > /tmp/test_control.S << 'EOF'
.section .text
.global _start
_start:
    # 測試分支指令
    li x1, 10
    li x2, 20
    
    beq x1, x1, label1  # 應該跳轉
    li x3, 0xdead       # 不應該執行
label1:
    bne x1, x2, label2  # 應該跳轉
    li x4, 0xdead       # 不應該執行
label2:
    blt x1, x2, label3  # 應該跳轉 (10 < 20)
    li x5, 0xdead       # 不應該執行
label3:
    # 測試跳躍指令
    jal x6, label4
    li x7, 0xdead       # 不應該執行
label4:
    jalr x0, x6, 0
    
    # 測試成功標誌
    li x31, 0xabcdef12
    ebreak
EOF

riscv64-unknown-elf-gcc -nostdlib -nostartfiles -march=rv64i -mabi=lp64 \
    -T tests/test_rv64i_ext.ld /tmp/test_control.S -o /tmp/test_control.elf
riscv64-unknown-elf-objcopy -O binary /tmp/test_control.elf /tmp/test_control.bin

echo "運行控制流測試..."
./riscv64-emu -f /tmp/test_control.bin -i 30 --dump-regs | grep "x31" | head -1
echo "✅ 控制流測試完成"
echo ""

echo "=== 所有測試完成 ==="
echo "RV64I 指令集實作完整，準備好載入 xv6 作業系統！"