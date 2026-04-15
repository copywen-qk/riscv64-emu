#!/bin/bash
# RISC-V 64 擴展指令集測試腳本

set -e

echo "=== RISC-V 64 擴展指令集測試 ==="
echo "編譯時間: $(date)"
echo ""

# 編譯測試程式
echo "1. 編譯測試組合語言程式..."
riscv64-unknown-elf-gcc -nostdlib -nostartfiles -march=rv64i -mabi=lp64 \
    -T tests/test_rv64i_ext.ld \
    tests/test_rv64i_ext.S -o tests/test_rv64i_ext.elf

echo "2. 提取二進位檔案..."
riscv64-unknown-elf-objcopy -O binary tests/test_rv64i_ext.elf tests/test_rv64i_ext.bin

echo "3. 反組譯檢查..."
riscv64-unknown-elf-objdump -d tests/test_rv64i_ext.elf > tests/test_rv64i_ext.disasm

echo "4. 運行模擬器測試..."
echo ""

# 運行模擬器
./riscv64-emu -f tests/test_rv64i_ext.bin -i 100 --trace --dump-regs

echo ""
echo "=== 測試完成 ==="
echo "如果看到暫存器 x31 = 0x12345678，表示所有測試通過！"