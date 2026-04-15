#!/bin/bash

echo "=== RISC-V 64 模擬器演示 ==="
echo "專案路徑: /home/openclaw/.openclaw/workspace/riscv64-emu/"
echo ""

# 1. 顯示專案結構
echo "1. 專案目錄結構:"
find . -type f -name "*.c" -o -name "*.h" -o -name "Makefile" | sort | head -20
echo ""

# 2. 編譯專案
echo "2. 編譯專案:"
make clean
make
echo ""

# 3. 運行內建測試
echo "3. 運行內建測試:"
./riscv64-emu --test
echo ""

# 4. 生成測試二進位檔案
echo "4. 生成測試二進位檔案:"
gcc -o tests/gen_test tests/test_binary.c
./tests/gen_test
echo ""

# 5. 顯示測試指令
echo "5. 測試指令序列:"
echo "  1. addi x1, x0, 42      // x1 = 42"
echo "  2. addi x2, x0, 100     // x2 = 100"
echo "  3. add x3, x1, x2       // x3 = x1 + x2 = 142"
echo "  4. lui x4, 0x12345      // x4 = 0x12345000"
echo "  5. auipc x5, 0x1000     // x5 = PC + 0x1000"
echo "  6. jal x6, +16          // 跳躍到指令 10"
echo "  7. addi x7, x0, 1       // 不應該執行"
echo "  8. addi x7, x0, 0       // x7 = 0 (成功標誌)"
echo "  9. ebreak               // 停止執行"
echo ""

# 6. 運行演示測試
echo "6. 運行演示測試程式:"
gcc -o tests/demo tests/demo_test.c
./tests/demo
echo ""

echo "=== 演示完成 ==="
echo "模擬器已成功實現:"
echo "  - CPU 狀態結構 (32 GPR + PC)"
echo "  - 128MB 記憶體系統"
echo "  - Fetch-Decode-Execute 循環"
echo "  - RV64I 基礎指令集"
echo "  - 完整的測試框架"