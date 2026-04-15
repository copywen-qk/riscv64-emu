#!/bin/bash

echo "=== 簡單的 DiffTest 測試腳本 ==="
echo "這個腳本會測試 DiffTest 系統的各個組件"
echo ""

# 1. 檢查環境
echo "1. 檢查系統環境..."
which verilator > /dev/null
if [ $? -eq 0 ]; then
    echo "   ✅ Verilator 已安裝"
else
    echo "   ❌ Verilator 未安裝"
    echo "      請執行: sudo apt-get install verilator"
    exit 1
fi

# 2. 檢查 Verilog 檔案
echo "2. 檢查 Verilog 檔案..."
if [ -f "verilog/rv64_simple_core.v" ]; then
    echo "   ✅ Verilog 檔案存在"
else
    echo "   ❌ Verilog 檔案不存在"
    exit 1
fi

# 3. 嘗試編譯 Verilog 模型
echo "3. 嘗試編譯 Verilog 模型..."
mkdir -p build/verilog
cd build/verilog

verilator --cc --exe --build \
          --top-module rv64_simple_core \
          -Mdir . \
          ../../verilog/rv64_simple_core.v \
          ../../src/difftest/difftest.cpp

if [ $? -eq 0 ]; then
    echo "   ✅ Verilog 模型編譯成功"
else
    echo "   ❌ Verilog 模型編譯失敗"
    cd ../..
    exit 1
fi

cd ../..

# 4. 檢查生成的檔案
echo "4. 檢查生成的檔案..."
if [ -f "build/verilog/Vrv64_simple_core.h" ]; then
    echo "   ✅ Verilog 標頭檔案生成成功"
else
    echo "   ❌ Verilog 標頭檔案生成失敗"
    exit 1
fi

if [ -f "build/verilog/Vrv64_simple_core__ALL.a" ]; then
    echo "   ✅ Verilog 靜態庫生成成功"
else
    echo "   ❌ Verilog 靜態庫生成失敗"
    exit 1
fi

# 5. 編譯測試程式
echo "5. 編譯測試程式..."
g++ -std=c++11 -Wall -Wextra -O2 -g \
    -I./include -I/usr/share/verilator/include -I./build/verilog \
    -o build/test_difftest \
    src/difftest/test_integration.c \
    src/difftest/difftest.cpp \
    build/verilog/Vrv64_simple_core__ALL.a \
    -lm

if [ $? -eq 0 ]; then
    echo "   ✅ 測試程式編譯成功"
else
    echo "   ❌ 測試程式編譯失敗"
    exit 1
fi

# 6. 運行測試
echo "6. 運行測試..."
echo ""
./build/test_difftest

if [ $? -eq 0 ]; then
    echo ""
    echo "✅ 所有測試通過！"
    echo ""
    echo "DiffTest 系統組件："
    echo "  - Verilog 參考模型: ✅ 編譯成功"
    echo "  - C++ DiffTest 核心: ✅ 編譯成功"
    echo "  - C 語言包裝器: ✅ 編譯成功"
    echo "  - 測試框架: ✅ 運行成功"
else
    echo ""
    echo "❌ 測試失敗"
    exit 1
fi

echo ""
echo "=== 下一步 ==="
echo "要將 DiffTest 整合到主模擬器，請執行："
echo "1. 在主模擬器中啟用 ENABLE_DIFFTEST 編譯選項"
echo "2. 在 cpu_execute_one() 函數中添加 difftest_check() 呼叫"
echo "3. 確保記憶體系統與 DiffTest 同步"
echo ""
echo "當前專案狀態已更新在 PROJECT_STATE.md"