#!/bin/bash

# xv6-riscv 測試腳本

set -e

XV6_DIR="../xv6-riscv"
XV6_KERNEL="$XV6_DIR/kernel/kernel"

if [ ! -f "$XV6_KERNEL" ]; then
    echo "錯誤: 找不到 xv6 核心檔案"
    echo "請先運行 ./scripts/setup_xv6.sh"
    exit 1
fi

if [ ! -f "./riscv64-emu" ]; then
    echo "錯誤: 找不到模擬器執行檔"
    echo "請先執行 'make' 編譯模擬器"
    exit 1
fi

echo "=== 測試 xv6-riscv 啟動 ==="
echo "核心檔案: $XV6_KERNEL"
echo "模擬器: ./riscv64-emu"
echo "時間: $(date)"
echo ""

# 顯示核心資訊
echo "核心資訊:"
riscv64-unknown-elf-readelf -h "$XV6_KERNEL" | grep -E "(Class|Machine|Entry|Type|Flags)"
echo ""

# 測試 1: 簡單載入測試
echo "測試 1: 簡單載入測試 (10 條指令)..."
./riscv64-emu -e "$XV6_KERNEL" \
    --dtb 0x87000000 \
    -i 10 \
    --trace \
    --dump-regs

echo ""

# 測試 2: 擴展測試 (100 條指令)
read -p "是否執行擴展測試 (100 條指令)? (y/N): " -n 1 -r
echo
if [[ $REPLY =~ ^[Yy]$ ]]; then
    echo "測試 2: 擴展測試 (100 條指令)..."
    ./riscv64-emu -e "$XV6_KERNEL" \
        --dtb 0x87000000 \
        -i 100 \
        --trace \
        --dump-regs
fi

echo ""

# 測試 3: DiffTest 測試
if [ -f "./riscv64-emu-difftest" ]; then
    read -p "是否執行 DiffTest 測試? (y/N): " -n 1 -r
    echo
    if [[ $REPLY =~ ^[Yy]$ ]]; then
        echo "測試 3: DiffTest 測試..."
        ./riscv64-emu-difftest -e "$XV6_KERNEL" \
            --dtb 0x87000000 \
            -i 50 \
            --trace
    fi
else
    echo "⚠️  DiffTest 模擬器未編譯"
    echo "執行 'make difftest' 編譯帶有 DiffTest 的模擬器"
fi

echo ""
echo "=== 測試完成 ==="
echo "如果遇到問題，請檢查:"
echo "1. 指令集支援是否完整"
echo "2. 記憶體映射是否正確"
echo "3. 外設配置是否正確"
echo "4. 使用 --trace 查看詳細執行軌跡"
