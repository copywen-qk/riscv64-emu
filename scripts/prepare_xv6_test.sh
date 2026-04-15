#!/bin/bash

# xv6-riscv 啟動準備腳本
# 準備測試環境和範例 ELF 檔案

set -e

echo "=== 準備 xv6-riscv 測試環境 ==="
echo "時間: $(date)"
echo ""

# 檢查必要工具
echo "檢查必要工具..."
if command -v riscv64-unknown-elf-gcc > /dev/null 2>&1; then
    echo "✅ RISC-V 工具鏈已安裝"
    RISCV_TOOLS=1
else
    echo "⚠️  RISC-V 工具鏈未安裝"
    echo "安裝指令:"
    echo "  Ubuntu/Debian: sudo apt-get install gcc-riscv64-unknown-elf"
    echo "  macOS: brew install riscv-tools"
    RISCV_TOOLS=0
fi

echo ""

# 創建測試 ELF 檔案
echo "創建測試 ELF 檔案..."

# 創建一個簡單的 RISC-V 測試程式
cat > xv6_test_start.S << 'EOF'
# xv6-riscv 風格啟動程式碼
# 參考: https://github.com/mit-pdos/xv6-riscv

#include "riscv.h"

.section .text
.global _entry
_entry:
    # 設置堆疊指標 (sp)
    # xv6 使用 0x80000000 作為初始堆疊頂部
    li sp, 0x80000000
    
    # 清除 BSS 段
    la a0, _bss_start
    la a1, _bss_end
    bgeu a0, a1, 2f
1:
    sd zero, (a0)
    addi a0, a0, 8
    bltu a0, a1, 1b
2:
    
    # 呼叫 main 函數
    # 按照 xv6 啟動約定:
    # a0 = hart ID (0)
    # a1 = DTB 位址 (由模擬器提供)
    call main
    
    # 如果 main 返回，進入無限循環
1:
    j 1b

.section .bss
.align 4
_bss_start:
    .skip 4096  # 4KB BSS
_bss_end:

.section .data
.align 4
hello_msg:
    .asciz "Hello from xv6 test!\n"

.section .text
.global main
main:
    # 函數序言
    addi sp, sp, -16
    sd ra, 8(sp)
    sd fp, 0(sp)
    addi fp, sp, 16
    
    # 列印歡迎訊息
    la a0, hello_msg
    call printf
    
    # 簡單計算測試
    li a0, 42
    li a1, 100
    add a2, a0, a1  # a2 = 142
    
    # 列印結果
    mv a0, a2
    call print_num
    
    # 函數結尾
    ld ra, 8(sp)
    ld fp, 0(sp)
    addi sp, sp, 16
    ret

# 簡單的 printf 函數 (簡化版)
printf:
    # 這裡簡化為直接呼叫 UART 輸出
    # 實際 xv6 會使用 console 驅動
    ret

# 簡單的數字列印函數
print_num:
    # 簡化實現
    ret
EOF

cat > xv6_test_linker.ld << 'EOF'
/* xv6-riscv 風格連結器腳本 */
OUTPUT_FORMAT("elf64-littleriscv")
OUTPUT_ARCH(riscv)
ENTRY(_entry)

SECTIONS
{
    /* xv6 從 0x80000000 開始 */
    . = 0x80000000;
    
    .text : {
        *(.text .text.*)
    }
    
    .rodata : {
        *(.rodata .rodata.*)
    }
    
    .data : {
        *(.data .data.*)
    }
    
    .bss : {
        _bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        _bss_end = .;
    }
    
    /DISCARD/ : {
        *(.comment)
        *(.note*)
    }
}
EOF

if [ $RISCV_TOOLS -eq 1 ]; then
    echo "編譯測試 ELF 檔案..."
    riscv64-unknown-elf-gcc -march=rv64g -mabi=lp64 -nostdlib -static \
        -T xv6_test_linker.ld -o xv6_test.elf xv6_test_start.S
    
    if [ -f "xv6_test.elf" ]; then
        echo "✅ 測試 ELF 檔案創建成功: xv6_test.elf"
        
        # 顯示 ELF 資訊
        echo ""
        echo "ELF 檔案資訊:"
        riscv64-unknown-elf-readelf -h xv6_test.elf
        echo ""
        riscv64-unknown-elf-readelf -l xv6_test.elf
        
        # 測試模擬器載入
        echo ""
        echo "測試模擬器載入..."
        ./riscv64-emu -e xv6_test.elf --dtb 0x87000000 -i 100 --trace --dump-regs
    else
        echo "❌ ELF 檔案創建失敗"
    fi
else
    echo "⚠️  跳過編譯 (需要 RISC-V 工具鏈)"
fi

echo ""

# 創建 xv6 啟動測試腳本
cat > start_xv6.sh << 'EOF'
#!/bin/bash

# xv6-riscv 啟動測試腳本

set -e

echo "=== xv6-riscv 啟動測試 ==="
echo ""

if [ ! -f "./riscv64-emu" ]; then
    echo "錯誤: 找不到模擬器執行檔"
    echo "請先執行 'make' 編譯模擬器"
    exit 1
fi

if [ $# -eq 0 ]; then
    echo "使用方法: $0 <xv6.elf>"
    echo ""
    echo "範例:"
    echo "  $0 xv6_test.elf"
    echo "  $0 ../xv6-riscv/kernel/kernel"
    exit 1
fi

XV6_ELF=$1

if [ ! -f "$XV6_ELF" ]; then
    echo "錯誤: 找不到 ELF 檔案: $XV6_ELF"
    exit 1
fi

echo "載入 xv6 核心: $XV6_ELF"
echo "DTB 位址: 0x87000000"
echo "啟動參數: a0=0 (hart ID), a1=0x87000000 (DTB)"
echo ""

# 檢查 ELF 架構
echo "檢查 ELF 檔案..."
if command -v readelf > /dev/null 2>&1; then
    readelf -h "$XV6_ELF" | grep -E "(Class|Machine|Entry)"
fi

echo ""
echo "啟動模擬器..."
echo "========================================"

# 啟動模擬器
./riscv64-emu -e "$XV6_ELF" \
    --dtb 0x87000000 \
    --trace \
    --dump-regs \
    -i 1000

echo ""
echo "========================================"
echo "測試完成"
echo ""
echo "如果模擬器停止或出現錯誤，請檢查:"
echo "1. ELF 檔案是否為 64 位元 RISC-V 架構"
echo "2. 進入點是否正確 (應為 0x80000000)"
echo "3. 記憶體映射是否正確"
echo "4. 使用 --trace 查看指令執行軌跡"
EOF

chmod +x start_xv6.sh

echo "✅ 啟動腳本創建成功: start_xv6.sh"
echo ""
echo "使用方法:"
echo "  ./start_xv6.sh <xv6.elf>"
echo ""
echo "範例:"
echo "  ./start_xv6.sh xv6_test.elf"
echo ""

# 清理暫存檔案
rm -f xv6_test_start.S xv6_test_linker.ld

echo "=== 準備完成 ==="
echo ""
echo "下一步:"
echo "1. 下載 xv6-riscv 原始碼:"
echo "   git clone https://github.com/mit-pdos/xv6-riscv.git"
echo ""
echo "2. 編譯 xv6 核心:"
echo "   cd xv6-riscv && make"
echo ""
echo "3. 使用模擬器啟動:"
echo "   ./start_xv6.sh ../xv6-riscv/kernel/kernel"
echo ""
echo "4. 使用 DiffTest 除錯:"
echo "   make difftest"
echo "   ./riscv64-emu-difftest -e ../xv6-riscv/kernel/kernel --dtb 0x87000000"