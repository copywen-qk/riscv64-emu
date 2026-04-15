#!/bin/bash
# 編譯 RISC-V 測試程式

set -e

# 檢查 riscv64-unknown-elf-gcc 是否可用
if ! command -v riscv64-unknown-elf-gcc &> /dev/null; then
    echo "錯誤: riscv64-unknown-elf-gcc 未安裝"
    echo "請安裝 RISC-V 工具鏈:"
    echo "  Ubuntu: sudo apt-get install gcc-riscv64-unknown-elf"
    echo "  macOS: brew install riscv-tools"
    exit 1
fi

# 輸入檔案
ASM_FILE="$1"
if [ -z "$ASM_FILE" ]; then
    echo "用法: $0 <彙編檔案>"
    exit 1
fi

# 輸出檔案名稱
BASE_NAME=$(basename "$ASM_FILE" .s)
BIN_FILE="${BASE_NAME}.bin"
ELF_FILE="${BASE_NAME}.elf"
DUMP_FILE="${BASE_NAME}.dump"

echo "編譯: $ASM_FILE"

# 編譯為 ELF 檔案
riscv64-unknown-elf-gcc \
    -march=rv64i -mabi=lp64 \
    -march=rv64i_zicsr \
    -mabi=lp64 \
    -nostdlib \
    -static \
    -Ttext=0x80000000 \
    -o "$ELF_FILE" \
    "$ASM_FILE"

# 生成反組譯
riscv64-unknown-elf-objdump -d "$ELF_FILE" > "$DUMP_FILE"

# 提取二進位碼
riscv64-unknown-elf-objcopy -O binary "$ELF_FILE" "$BIN_FILE"

# 顯示檔案資訊
echo "生成檔案:"
echo "  ELF: $ELF_FILE"
echo "  BIN: $BIN_FILE"
echo "  DUMP: $DUMP_FILE"

# 顯示檔案大小
BIN_SIZE=$(stat -f%z "$BIN_FILE" 2>/dev/null || stat -c%s "$BIN_FILE")
echo "二進位檔案大小: $BIN_SIZE 位元組"

# 顯示前幾個指令
echo -e "\n前 16 位元組二進位內容:"
hexdump -C -n 16 "$BIN_FILE"

echo -e "\n反組譯輸出:"
head -20 "$DUMP_FILE"