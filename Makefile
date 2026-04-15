# RISC-V 64 模擬器 Makefile
# 支援 DiffTest 與 Verilator 整合

# 編譯器設定
CC = gcc
CXX = g++
CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -g -Wno-array-bounds
CXXFLAGS = -std=c++11 -Wall -Wextra -Werror -O2 -g -Wno-array-bounds
INCLUDES = -I./include -I/usr/share/verilator/include
LDFLAGS = -lm

# 目標檔案
TARGET = riscv64-emu
TARGET_DIFFTEST = riscv64-emu-difftest

# 原始碼目錄 (基本版本排除 difftest_wrapper.c)
SRC_DIRS = src src/cpu src/memory src/device
SRC_FILES = $(wildcard $(addsuffix /*.c, $(SRC_DIRS)))

# DiffTest 相關檔案
DIFFTEST_C_FILES = src/difftest/difftest_wrapper.c src/difftest/test_integration.c
DIFFTEST_CPP_FILES = src/difftest/difftest.cpp
CPP_FILES = $(wildcard src/difftest/*.cpp)

# 物件檔案
OBJ_DIR = build/obj
OBJ_FILES = $(patsubst %.c, $(OBJ_DIR)/%.o, $(SRC_FILES))

# DiffTest 物件檔案
DIFFTEST_OBJ_FILES = $(patsubst %.c, $(OBJ_DIR)/%.o, $(DIFFTEST_C_FILES))
DIFFTEST_CPP_OBJ_FILES = $(patsubst %.cpp, $(OBJ_DIR)/%.o, $(DIFFTEST_CPP_FILES))

# Verilog 相關
VERILOG_SRC = verilog/rv64_simple_core.v
VERILOG_BUILD_DIR = build/verilog
VERILATOR_FLAGS = --cc --exe --build --top-module rv64_simple_core -Mdir $(VERILOG_BUILD_DIR)

# 預設目標
all: $(TARGET)

# 帶 DiffTest 的目標
difftest: $(TARGET_DIFFTEST)

# 建立目錄結構
$(OBJ_DIR):
	@mkdir -p $(OBJ_DIR)
	@mkdir -p $(addprefix $(OBJ_DIR)/, $(SRC_DIRS))

# 建立 Verilog 建置目錄
$(VERILOG_BUILD_DIR):
	@mkdir -p $(VERILOG_BUILD_DIR)

# 使用 Verilator 編譯 Verilog 模型
$(VERILOG_BUILD_DIR)/Vrv64_simple_core.cpp: $(VERILOG_SRC) | $(VERILOG_BUILD_DIR)
	@echo "🔄 編譯 Verilog 模型..."
	verilator $(VERILATOR_FLAGS) $(VERILOG_SRC) src/difftest/difftest.cpp
	@echo "✅ Verilog 模型編譯完成"

# 連結主執行檔 (無 DiffTest)
$(TARGET): $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $(OBJ_FILES) $(LDFLAGS)
	@echo "✅ 編譯完成: $(TARGET)"

# 連結 DiffTest 執行檔
$(TARGET_DIFFTEST): CFLAGS += -DENABLE_DIFFTEST
$(TARGET_DIFFTEST): $(OBJ_FILES) $(DIFFTEST_OBJ_FILES) $(DIFFTEST_CPP_OBJ_FILES) $(VERILOG_BUILD_DIR)/Vrv64_simple_core__ALL.a
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ \
	       $(OBJ_FILES) $(DIFFTEST_OBJ_FILES) $(DIFFTEST_CPP_OBJ_FILES) \
	       $(VERILOG_BUILD_DIR)/Vrv64_simple_core__ALL.a \
	       $(LDFLAGS)
	@echo "✅ 編譯完成: $(TARGET_DIFFTEST) (帶 DiffTest)"

# 編譯 C 檔案
$(OBJ_DIR)/%.o: %.c | $(OBJ_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# 編譯 C++ 檔案
$(OBJ_DIR)/%.o: %.cpp | $(OBJ_DIR)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# 清理
clean:
	rm -rf $(OBJ_DIR) $(TARGET) $(TARGET_DIFFTEST)
	@echo "🧹 清理完成"

# 深度清理 (包括 Verilator 檔案)
distclean: clean
	rm -rf $(VERILOG_BUILD_DIR)
	@echo "🧹 深度清理完成"

# 測試
test: $(TARGET)
	@echo "🔧 執行測試..."
	@./$(TARGET) --test

# DiffTest 測試
test-difftest: $(TARGET_DIFFTEST)
	@echo "🔧 執行 DiffTest 測試..."
	@./$(TARGET_DIFFTEST) --test

# 除錯版本
debug: CFLAGS += -DDEBUG -O0
debug: CXXFLAGS += -DDEBUG -O0
debug: clean $(TARGET)

# 靜態分析
analyze:
	@echo "🔍 執行靜態分析..."
	@cppcheck --enable=all --suppress=missingIncludeSystem src

# 格式檢查
format:
	@echo "🎨 格式化程式碼..."
	@find src -name "*.c" -o -name "*.h" -o -name "*.cpp" | xargs clang-format -i 2>/dev/null || echo "請安裝 clang-format"
	@find verilog -name "*.v" | xargs verible-verilog-format --inplace 2>/dev/null || echo "請安裝 verible-verilog-format"

# 檢查 Verilator
check-verilator:
	@which verilator > /dev/null 2>&1 && echo "✅ Verilator 已安裝" || echo "❌ Verilator 未安裝"

# 幫助
help:
	@echo "可用指令:"
	@echo "  make all              - 編譯專案 (預設)"
	@echo "  make difftest         - 編譯帶 DiffTest 的版本"
	@echo "  make clean            - 清理編譯檔案"
	@echo "  make distclean        - 深度清理 (包括 Verilator 檔案)"
	@echo "  make test             - 執行測試"
	@echo "  make test-difftest    - 執行 DiffTest 測試"
	@echo "  make debug            - 編譯除錯版本"
	@echo "  make analyze          - 執行靜態分析"
	@echo "  make format           - 格式化程式碼"
	@echo "  make check-verilator  - 檢查 Verilator 是否安裝"
	@echo "  make help             - 顯示此幫助"

.PHONY: all difftest clean distclean test test-difftest debug analyze format check-verilator help