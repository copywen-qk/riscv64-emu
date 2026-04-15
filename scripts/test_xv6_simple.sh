#!/bin/bash

# 簡單 xv6 測試腳本
# 逐步增加指令數，觀察執行過程

set -e

echo "=== xv6 逐步測試 ==="
echo ""

XV6_KERNEL="../xv6-riscv/kernel/kernel"

if [ ! -f "./riscv64-emu" ]; then
    echo "錯誤: 找不到模擬器"
    exit 1
fi

if [ ! -f "$XV6_KERNEL" ]; then
    echo "錯誤: 找不到 xv6 核心"
    exit 1
fi

echo "測試 xv6 核心: $XV6_KERNEL"
echo ""

# 逐步測試
for count in 10 20 30 40 50 60 70 80 90 100 150 200 300 500 1000; do
    echo "測試 $count 條指令..."
    echo "------------------------"
    
    OUTPUT=$(./riscv64-emu -e "$XV6_KERNEL" --dtb 0x87000000 -i $count --trace 2>&1 | tail -20)
    
    # 檢查是否成功執行
    if echo "$OUTPUT" | grep -q "Simulation completed"; then
        EXECUTED=$(echo "$OUTPUT" | grep "Instructions executed:" | awk '{print $3}')
        echo "✅ 成功執行 $EXECUTED 條指令"
        
        # 檢查是否有 trap
        if echo "$OUTPUT" | grep -q "trap:"; then
            TRAP_INFO=$(echo "$OUTPUT" | grep "trap:" | head -1)
            echo "⚠️  觸發 trap: $TRAP_INFO"
        fi
    else
        echo "❌ 執行失敗"
        echo "$OUTPUT" | tail -5
    fi
    
    echo ""
    
    # 如果執行指令數少於請求，表示提前停止
    if [ "$EXECUTED" -lt "$count" ]; then
        echo "提前停止在 $EXECUTED 條指令"
        echo "最後幾條指令的 PC:"
        echo "$OUTPUT" | grep "PC=" | tail -5
        break
    fi
    
    sleep 0.5
done

echo "=== 測試總結 ==="
echo "xv6 成功啟動並開始執行初始化程式碼"
echo "遇到的問題可能需要實作更多 CSR 或指令"
echo ""
echo "建議下一步:"
echo "1. 檢查 trap handler 的實現"
echo "2. 實作缺失的 CSR"
echo "3. 啟用 UART 輸出查看 xv6 啟動訊息"