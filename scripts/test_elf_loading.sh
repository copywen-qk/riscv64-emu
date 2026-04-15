#!/bin/bash
# 測試 ELF 檔案載入功能

set -e

echo "=== 測試 ELF 檔案載入功能 ==="
echo "測試時間: $(date)"
echo ""

# 創建一個簡單的測試 ELF 檔案
cat > /tmp/simple_test.c << 'EOF'
// 簡單的 RISC-V 64 測試程式
int main() {
    // 簡單的計算
    int a = 10;
    int b = 20;
    int c = a + b;
    
    // 成功標誌
    asm volatile("li x31, 0x5555aaaa");
    asm volatile("ebreak");
    
    return c;
}
EOF

echo "1. 編譯測試程式..."
riscv64-unknown-elf-gcc -O2 -march=rv64i -mabi=lp64 \
    -nostdlib -ffreestanding \
    -Ttext=0x80000000 \
    /tmp/simple_test.c -o /tmp/simple_test.elf

echo "2. 檢查 ELF 檔案..."
riscv64-unknown-elf-readelf -h /tmp/simple_test.elf
echo ""

echo "3. 反組譯檢查..."
riscv64-unknown-elf-objdump -d /tmp/simple_test.elf | head -30
echo ""

echo "4. 使用模擬器載入 ELF 檔案..."
./riscv64-emu -e /tmp/simple_test.elf -i 50 --dump-regs | grep -A2 "Register Dump"

echo ""
echo "=== ELF 載入測試完成 ==="
echo "如果看到 x31 = 0x5555aaaa，表示 ELF 載入成功！"