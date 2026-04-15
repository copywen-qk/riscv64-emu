#!/bin/bash

# 擴展 xv6 測試腳本

set -e

echo "=== xv6-riscv 擴展測試 ==="
echo "時間: $(date)"
echo ""

# 檢查環境
if [ ! -f "./riscv64-emu" ]; then
    echo "錯誤: 找不到模擬器執行檔"
    echo "請先執行 'make' 編譯模擬器"
    exit 1
fi

XV6_KERNEL="../xv6-riscv/kernel/kernel"

if [ ! -f "$XV6_KERNEL" ]; then
    echo "錯誤: 找不到 xv6 核心檔案"
    echo "請先編譯 xv6"
    exit 1
fi

echo "✅ 準備完成"
echo "核心: $XV6_KERNEL"
echo ""

# 測試 1: 基礎執行測試
echo "=== 測試 1: 基礎執行測試 (100 條指令) ==="
echo ""

./riscv64-emu -e "$XV6_KERNEL" \
    --dtb 0x87000000 \
    -i 100 \
    --trace

echo ""
echo "=== 測試 2: 擴展執行測試 (1000 條指令) ==="
read -p "是否執行擴展測試? (y/N): " -n 1 -r
echo
if [[ $REPLY =~ ^[Yy]$ ]]; then
    echo ""
    ./riscv64-emu -e "$XV6_KERNEL" \
        --dtb 0x87000000 \
        -i 1000 \
        --trace
fi

echo ""
echo "=== 測試 3: 啟用 UART 輸出 ==="
read -p "是否啟用 UART 輸出測試? (y/N): " -n 1 -r
echo
if [[ $REPLY =~ ^[Yy]$ ]]; then
    echo ""
    echo "注意: xv6 會嘗試透過 UART 輸出訊息"
    echo "這需要 UART 裝置正確實作"
    echo ""
    
    ./riscv64-emu -e "$XV6_KERNEL" \
        --dtb 0x87000000 \
        -i 500 \
        --uart \
        --trace
fi

echo ""
echo "=== 測試 4: DiffTest 驗證 ==="
if [ -f "./riscv64-emu-difftest" ]; then
    read -p "是否執行 DiffTest 驗證? (y/N): " -n 1 -r
    echo
    if [[ $REPLY =~ ^[Yy]$ ]]; then
        echo ""
        echo "執行 DiffTest 驗證..."
        echo ""
        
        ./riscv64-emu-difftest -e "$XV6_KERNEL" \
            --dtb 0x87000000 \
            -i 200 \
            --trace
    fi
else
    echo "⚠️  DiffTest 模擬器未編譯"
    echo "執行 'make difftest' 編譯帶有 DiffTest 的模擬器"
fi

echo ""
echo "=== 測試完成 ==="
echo "時間: $(date)"
echo ""
echo "分析:"
echo "1. 如果模擬器成功執行多條指令，表示基礎架構正確"
echo "2. 如果遇到非法指令，需要實作對應的指令"
echo "3. 如果卡死，可能是記憶體或外設問題"
echo "4. 使用 --trace 查看詳細執行軌跡"
echo ""
echo "下一步:"
echo "1. 逐步增加指令數，觀察 xv6 啟動過程"
echo "2. 啟用 UART 輸出，查看 xv6 啟動訊息"
echo "3. 使用 DiffTest 確保正確性"
echo "4. 最終目標: 看到 xv6 shell 提示字元"