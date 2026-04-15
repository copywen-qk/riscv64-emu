#!/bin/bash

# 重新編譯 xv6 不使用壓縮指令

set -e

echo "=== 重新編譯 xv6 不使用壓縮指令 ==="
echo ""

XV6_DIR="../xv6-riscv"

if [ ! -d "$XV6_DIR" ]; then
    echo "錯誤: xv6 目錄不存在"
    exit 1
fi

cd "$XV6_DIR"

echo "備份原始 Makefile..."
cp Makefile Makefile.backup

echo "修改 Makefile 移除壓縮指令支援..."
# 將 -march=rv64gc 改為 -march=rv64g
sed -i 's/-march=rv64gc/-march=rv64g/g' Makefile

echo "檢查修改..."
grep -n "march" Makefile

echo ""
echo "清理舊的編譯結果..."
make clean

echo ""
echo "重新編譯 xv6..."
make -j$(nproc)

if [ $? -eq 0 ]; then
    echo ""
    echo "✅ xv6 重新編譯成功！"
    echo ""
    
    # 檢查編譯結果
    if [ -f "kernel/kernel" ]; then
        echo "核心檔案資訊:"
        riscv64-unknown-elf-readelf -h kernel/kernel | grep -E "(Class|Machine|Entry|Type|Flags)"
        
        echo ""
        echo "檢查前幾條指令:"
        riscv64-unknown-elf-objdump -d kernel/kernel | head -20
        
        echo ""
        echo "檢查是否還有壓縮指令:"
        # 壓縮指令的低 2 位元是 11 (0x3)
        # 檢查前 100 條指令中是否有低 2 位元不是 11 的
        riscv64-unknown-elf-objdump -d kernel/kernel | grep -E "^\\s+[0-9a-f]+:" | head -20 | \
            awk '{print $2}' | while read inst; do
                if [ ${#inst} -eq 4 ]; then
                    echo "警告: 發現 16 位元指令: $inst (可能是壓縮指令)"
                fi
            done
    fi
else
    echo ""
    echo "❌ xv6 重新編譯失敗"
    echo "恢復原始 Makefile..."
    cp Makefile.backup Makefile
    exit 1
fi

cd - > /dev/null

echo ""
echo "=== 完成 ==="
echo "現在可以測試不使用壓縮指令的 xv6 核心"