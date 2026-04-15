#!/bin/bash

# 指令集擴展腳本
# 分析 xv6 核心使用的指令

set -e

echo "=== 分析 xv6 核心指令使用 ==="
echo ""

XV6_DIR="../xv6-riscv"
XV6_KERNEL="$XV6_DIR/kernel/kernel"

if [ ! -f "$XV6_KERNEL" ]; then
    echo "錯誤: 找不到 xv6 核心檔案"
    echo "請先運行 ./scripts/setup_xv6.sh"
    exit 1
fi

echo "分析 xv6 核心: $XV6_KERNEL"
echo ""

# 使用 objdump 分析指令
echo "提取前 100 條指令..."
riscv64-unknown-elf-objdump -d "$XV6_KERNEL" | head -200 > /tmp/xv6_instructions.txt

echo "指令統計:"
echo "=========="

# 分析指令類型
grep -o "^\s*[0-9a-f]\+:\s*[0-9a-f]\{8\}\s*[a-z]\{2,5\}" /tmp/xv6_instructions.txt | \
    awk '{print $3}' | sort | uniq -c | sort -rn > /tmp/instruction_counts.txt

echo "最常用的指令:"
cat /tmp/instruction_counts.txt | head -20

echo ""
echo "指令分類:"
echo "---------"

# 分類指令
cat > /tmp/classify.py << 'EOF'
import sys
import re

# 指令分類
opcode_map = {
    '0x03': 'LOAD',
    '0x0f': 'FENCE',
    '0x13': 'OP-IMM',
    '0x17': 'AUIPC',
    '0x1b': 'OP-IMM-32',
    '0x23': 'STORE',
    '0x2f': 'AMO',
    '0x33': 'OP',
    '0x37': 'LUI',
    '0x3b': 'OP-32',
    '0x63': 'BRANCH',
    '0x67': 'JALR',
    '0x6f': 'JAL',
    '0x73': 'SYSTEM',
    '0x7b': 'MADD',
}

# 讀取指令
with open('/tmp/xv6_instructions.txt', 'r') as f:
    lines = f.readlines()

opcode_counts = {}
for line in lines:
    # 提取指令編碼 (例如: 0x00000297)
    match = re.search(r':\s+([0-9a-f]{8})', line)
    if match:
        inst = int(match.group(1), 16)
        opcode = inst & 0x7F
        opcode_hex = f'0x{opcode:02x}'
        
        if opcode_hex in opcode_map:
            opcode_name = opcode_map[opcode_hex]
        else:
            opcode_name = f'UNKNOWN(0x{opcode:02x})'
        
        opcode_counts[opcode_name] = opcode_counts.get(opcode_name, 0) + 1

# 輸出結果
print("操作碼統計:")
for opcode, count in sorted(opcode_counts.items(), key=lambda x: x[1], reverse=True):
    print(f"  {opcode:15s}: {count:3d}")
EOF

python3 /tmp/classify.py

echo ""
echo "詳細指令列表 (前 50 條):"
echo "----------------------"
riscv64-unknown-elf-objdump -d "$XV6_KERNEL" | grep -A1 "0000000080000000" | head -100

echo ""
echo "=== 分析完成 ==="
echo ""
echo "建議實作順序:"
echo "1. 最常用的 OP-IMM 指令 (addi, slli, etc.)"
echo "2. OP 指令 (add, sub, sll, etc.)"
echo "3. LOAD/STORE 指令"
echo "4. BRANCH/JAL 指令"
echo "5. SYSTEM 指令 (CSR 操作)"

# 清理
rm -f /tmp/xv6_instructions.txt /tmp/instruction_counts.txt /tmp/classify.py