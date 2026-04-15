#!/bin/bash

# 完整 xv6 測試腳本

set -e

echo "=== xv6-riscv 完整測試 ==="
echo "時間: $(date)"
echo ""

# 檢查環境
if [ ! -f "./riscv64-emu" ]; then
    echo "錯誤: 找不到模擬器執行檔"
    echo "請先執行 'make' 編譯模擬器"
    exit 1
fi

XV6_DIR="../xv6-riscv"
XV6_KERNEL="$XV6_DIR/kernel/kernel"

# 如果 xv6 不存在，嘗試下載
if [ ! -d "$XV6_DIR" ]; then
    echo "xv6-riscv 未找到，嘗試下載..."
    git clone https://github.com/mit-pdos/xv6-riscv.git "$XV6_DIR"
    
    if [ $? -ne 0 ]; then
        echo "❌ xv6-riscv 下載失敗"
        exit 1
    fi
fi

# 編譯 xv6
if [ ! -f "$XV6_KERNEL" ]; then
    echo "編譯 xv6-riscv..."
    cd "$XV6_DIR"
    make
    
    if [ $? -ne 0 ]; then
        echo "❌ xv6 編譯失敗"
        exit 1
    fi
    
    cd - > /dev/null
fi

echo "✅ xv6 核心準備完成: $XV6_KERNEL"
echo ""

# 顯示核心資訊
echo "核心資訊:"
riscv64-unknown-elf-readelf -h "$XV6_KERNEL" | grep -E "(Class|Machine|Entry|Type|Flags)"
echo ""

ENTRY_POINT=$(riscv64-unknown-elf-readelf -h "$XV6_KERNEL" | grep "Entry point" | awk '{print $3}')
echo "進入點: $ENTRY_POINT"

# 檢查進入點
if [ "$ENTRY_POINT" != "0x0000000080000000" ]; then
    echo "⚠️  警告: 進入點不是 0x80000000"
    echo "xv6 可能需要不同的啟動位址"
fi

echo ""
echo "=== 測試階段 1: 簡單載入測試 ==="
echo "執行 100 條指令..."
echo ""

./riscv64-emu -e "$XV6_KERNEL" \
    --dtb 0x87000000 \
    -i 100 \
    --trace \
    --dump-regs

echo ""
echo "=== 測試階段 2: 擴展測試 ==="
read -p "是否執行擴展測試 (500 條指令)? (y/N): " -n 1 -r
echo
if [[ $REPLY =~ ^[Yy]$ ]]; then
    echo "執行 500 條指令..."
    echo ""
    
    ./riscv64-emu -e "$XV6_KERNEL" \
        --dtb 0x87000000 \
        -i 500 \
        --trace \
        --dump-regs
fi

echo ""
echo "=== 測試階段 3: DiffTest 驗證 ==="
if [ -f "./riscv64-emu-difftest" ]; then
    read -p "是否執行 DiffTest 驗證? (y/N): " -n 1 -r
    echo
    if [[ $REPLY =~ ^[Yy]$ ]]; then
        echo "執行 DiffTest (100 條指令)..."
        echo ""
        
        ./riscv64-emu-difftest -e "$XV6_KERNEL" \
            --dtb 0x87000000 \
            -i 100 \
            --trace
    fi
else
    echo "⚠️  DiffTest 模擬器未編譯"
    echo "執行 'make difftest' 編譯帶有 DiffTest 的模擬器"
fi

echo ""
echo "=== 測試階段 4: 完整啟動測試 ==="
read -p "是否嘗試完整啟動 xv6 (最多 10000 條指令)? (y/N): " -n 1 -r
echo
if [[ $REPLY =~ ^[Yy]$ ]]; then
    echo "嘗試啟動 xv6 (最多 10000 條指令)..."
    echo "這可能需要一些時間..."
    echo ""
    
    # 啟用 UART 輸出
    ./riscv64-emu -e "$XV6_KERNEL" \
        --dtb 0x87000000 \
        -i 10000 \
        --uart \
        --trace
    
    echo ""
    echo "如果模擬器停止，可能是:"
    echo "1. xv6 成功啟動並等待輸入"
    echo "2. 遇到錯誤或例外"
    echo "3. 達到指令限制"
    echo ""
    echo "檢查 UART 輸出是否有 xv6 啟動訊息"
fi

echo ""
echo "=== 測試完成 ==="
echo "時間: $(date)"
echo ""
echo "後續步驟:"
echo "1. 如果遇到非法指令，使用 --trace 查看詳細資訊"
echo "2. 檢查記憶體映射和外設配置"
echo "3. 使用 DiffTest 進行除錯"
echo "4. 逐步增加指令數，觀察 xv6 啟動過程"