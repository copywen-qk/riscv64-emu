# xv6-riscv 啟動計畫

## 目標
在我們的 RISC-V 64 模擬器上成功啟動 MIT xv6-riscv 作業系統，並看到 shell 提示字元 `$`。

## 當前狀態
✅ **已完成的核心功能**:
1. RISC-V 64 模擬器核心
2. 基礎 RV64I 指令集 (addi, add, lui, auipc, jal, jalr, branch, load/store)
3. 特權模式與 CSR 支援
4. MMIO 外設 (UART 16550a, CLINT, PLIC)
5. SV39 MMU 虛擬記憶體
6. ELF Loader (64 位元 RISC-V ELF)
7. Device Tree Blob (DTB) 支援
8. DiffTest 框架 (Verilator 整合)

## 下一步：擴展指令集支援
xv6-riscv 需要完整的 RV64I 指令集。我們需要實作以下指令：

### 立即數運算 (OP-IMM)
- [x] ADDI
- [ ] SLTI (set less than immediate)
- [ ] SLTIU (set less than immediate unsigned)
- [ ] XORI
- [ ] ORI
- [ ] ANDI
- [ ] SLLI (shift left logical immediate)
- [ ] SRLI (shift right logical immediate)
- [ ] SRAI (shift right arithmetic immediate)

### 暫存器運算 (OP)
- [x] ADD
- [x] SUB
- [ ] SLL (shift left logical)
- [ ] SLT (set less than)
- [ ] SLTU (set less than unsigned)
- [ ] XOR
- [ ] SRL (shift right logical)
- [ ] SRA (shift right arithmetic)
- [ ] OR
- [ ] AND

### 記憶體指令
- [x] LB, LH, LW, LD (load)
- [x] SB, SH, SW, SD (store)
- [ ] FENCE (memory barrier)
- [ ] FENCE.I (instruction cache sync)

### 控制流指令
- [x] JAL
- [x] JALR
- [x] BEQ, BNE, BLT, BGE, BLTU, BGEU

### 系統指令
- [x] ECALL, EBREAK
- [x] MRET, SRET, WFI
- [x] CSR 指令 (CSRRW, CSRRS, CSRRC, CSRRWI, CSRRSI, CSRRCI)

## xv6 啟動流程
1. **Bootloader 階段** (entry.S)
   - 設置堆疊指標
   - 清除 BSS 段
   - 設置 trap vector
   - 跳轉到 main()

2. **核心初始化** (main.c)
   - 初始化 console (UART)
   - 初始化記憶體管理
   - 初始化行程管理
   - 初始化檔案系統
   - 建立第一個使用者行程 (init)

3. **使用者空間** (init.c)
   - 執行 shell (/bin/sh)
   - 顯示提示字元 `$`

## 測試策略
1. **逐步測試**:
   - 先測試簡單的 ELF 檔案
   - 逐步增加指令支援
   - 使用 DiffTest 驗證正確性

2. **DiffTest 除錯**:
   ```bash
   # 編譯帶有 DiffTest 的模擬器
   make difftest
   
   # 運行 xv6 並啟用 DiffTest
   ./riscv64-emu-difftest -e xv6.elf --dtb 0x87000000 --trace
   ```

3. **指令追蹤**:
   ```bash
   # 啟用指令追蹤
   ./riscv64-emu -e xv6.elf --dtb 0x87000000 --trace -i 1000
   ```

## 預期問題與解決方案
1. **非法指令例外**:
   - 使用 `--trace` 查看失敗的指令
   - 實作缺失的指令
   - 驗證指令編碼

2. **記憶體存取錯誤**:
   - 檢查 MMU 配置
   - 驗證虛擬到實體位址轉換
   - 檢查頁表權限

3. **外設通訊失敗**:
   - 驗證 UART 暫存器映射
   - 檢查中斷處理
   - 確認 CLINT/PLIC 配置

4. **卡死或無限循環**:
   - 使用指令計數限制 (`-i N`)
   - 檢查 CSR 狀態
   - 驗證 trap 處理

## 時間估計
1. **指令集擴展**: 2-3 小時
2. **xv6 核心載入測試**: 1-2 小時
3. **DiffTest 整合除錯**: 2-3 小時
4. **優化與修復**: 2-4 小時

**總計**: 7-12 小時

## 成功標準
1. 模擬器成功載入 xv6.elf
2. 執行至少 1000 條指令無錯誤
3. UART 輸出顯示 xv6 啟動訊息
4. 最終看到 shell 提示字元 `$`
5. DiffTest 驗證通過 (與 Verilog 模型一致)

## 資源
1. **xv6-riscv 原始碼**: https://github.com/mit-pdos/xv6-riscv
2. **RISC-V 手冊**: https://riscv.org/technical/specifications/
3. **QEMU virt 平台規格**: QEMU 文件
4. **Device Tree 規格**: https://devicetree.org/

---

**最後更新**: 2026-04-15 02:45 (Asia/Taipei)
**狀態**: 準備開始 xv6 整合測試