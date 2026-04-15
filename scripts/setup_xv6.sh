#!/bin/bash

# xv6-riscv 設置腳本
# 下載、編譯並測試 xv6-riscv

set -e

echo "=== 設置 xv6-riscv 測試環境 ==="
echo "時間: $(date)"
echo "工作目錄: $(pwd)"
echo ""

# 檢查必要工具
echo "檢查必要工具..."
REQUIRED_TOOLS=("git" "make" "riscv64-unknown-elf-gcc" "riscv64-unknown-elf-ld")
MISSING_TOOLS=()

for tool in "${REQUIRED_TOOLS[@]}"; do
    if ! command -v "$tool" > /dev/null 2>&1; then
        MISSING_TOOLS+=("$tool")
    fi
done

if [ ${#MISSING_TOOLS[@]} -gt 0 ]; then
    echo "❌ 缺少必要工具: ${MISSING_TOOLS[*]}"
    echo ""
    echo "安裝指令:"
    echo "  Ubuntu/Debian:"
    echo "    sudo apt-get update"
    echo "    sudo apt-get install git build-essential gcc-riscv64-unknown-elf"
    echo ""
    echo "  macOS:"
    echo "    brew install git riscv-tools"
    echo ""
    exit 1
fi

echo "✅ 所有必要工具已安裝"
echo ""

# 檢查當前目錄
if [ ! -f "./riscv64-emu" ]; then
    echo "⚠️  警告: 不在模擬器目錄中"
    echo "請在 riscv64-emu 目錄中運行此腳本"
    read -p "是否繼續? (y/N): " -n 1 -r
    echo
    if [[ ! $REPLY =~ ^[Yy]$ ]]; then
        exit 1
    fi
fi

# 創建 xv6 目錄
XV6_DIR="../xv6-riscv"
if [ ! -d "$XV6_DIR" ]; then
    echo "下載 xv6-riscv..."
    git clone https://github.com/mit-pdos/xv6-riscv.git "$XV6_DIR"
    
    if [ $? -eq 0 ]; then
        echo "✅ xv6-riscv 下載完成"
    else
        echo "❌ xv6-riscv 下載失敗"
        exit 1
    fi
else
    echo "✅ xv6-riscv 已存在於 $XV6_DIR"
    echo "更新原始碼..."
    cd "$XV6_DIR" && git pull && cd - > /dev/null
fi

echo ""

# 編譯 xv6
echo "編譯 xv6-riscv..."
cd "$XV6_DIR"

echo "檢查 Makefile 配置..."
if [ ! -f "Makefile" ]; then
    echo "❌ 找不到 Makefile"
    exit 1
fi

echo "執行 make..."
make

if [ $? -eq 0 ]; then
    echo "✅ xv6 編譯成功"
    
    # 檢查生成的檔案
    if [ -f "kernel/kernel" ]; then
        echo "✅ 核心檔案: kernel/kernel"
        ls -lh kernel/kernel
        
        echo ""
        echo "核心資訊:"
        riscv64-unknown-elf-readelf -h kernel/kernel | grep -E "(Class|Machine|Entry|Type)"
        
        ENTRY_POINT=$(riscv64-unknown-elf-readelf -h kernel/kernel | grep "Entry point" | awk '{print $3}')
        echo "進入點: $ENTRY_POINT"
        
        # 檢查進入點是否為 0x80000000
        if [ "$ENTRY_POINT" = "0x0000000080000000" ]; then
            echo "✅ 進入點正確 (0x80000000)"
        else
            echo "⚠️  進入點不正確: $ENTRY_POINT (預期: 0x80000000)"
        fi
    else
        echo "❌ 核心檔案未生成"
        exit 1
    fi
else
    echo "❌ xv6 編譯失敗"
    exit 1
fi

cd - > /dev/null

echo ""

# 創建測試腳本
echo "創建 xv6 測試腳本..."
cat > test_xv6.sh << 'EOF'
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
EOF

chmod +x test_xv6.sh

echo "✅ 測試腳本創建成功: test_xv6.sh"
echo ""
echo "使用方法:"
echo "  ./test_xv6.sh"
echo ""
echo "下一步:"
echo "1. 擴展指令集支援 (參考 XV6_LAUNCH_PLAN.md)"
echo "2. 運行測試: ./test_xv6.sh"
echo "3. 使用 DiffTest 除錯: make difftest && ./riscv64-emu-difftest ..."
echo ""
echo "=== 設置完成 ==="
echo "時間: $(date)"