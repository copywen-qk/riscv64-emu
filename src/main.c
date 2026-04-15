#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <time.h>
#include "cpu/cpu.h"
#include "memory/memory.h"
#include "../include/elf.h"
#include "../include/dtb.h"
#include "../include/common.h"
#include "../include/difftest.h"

// 全域變數
static CPUState *g_cpu = NULL;
static Memory *g_mem = NULL;
LogLevel g_log_level = LOG_INFO;

// 顯示使用說明
static void print_usage(const char *prog_name) {
    printf("RISC-V 64 Emulator - Reference NJU NEMU Architecture\n");
    printf("Usage: %s [options]\n", prog_name);
    printf("\nOptions:\n");
    printf("  -h, --help           Show this help message\n");
    printf("  -v, --verbose        Enable verbose output\n");
    printf("  -d, --debug          Enable debug mode\n");
    printf("  -t, --test           Run built-in tests\n");
    printf("  -i, --inst <count>   Execute specified number of instructions\n");
    printf("  -f, --file <file>    Load binary file\n");
    printf("  -e, --elf <file>     Load ELF file (kernel)\n");
    printf("  --dtb <addr>         DTB physical address (default: 0x87000000)\n");
    printf("  --dump-regs          Dump registers after execution\n");
    printf("  --dump-csrs          Dump CSRs after execution\n");
    printf("  --trace              Enable instruction tracing\n");
    printf("\nExamples:\n");
    printf("  %s -t                Run tests\n", prog_name);
    printf("  %s -i 1000           Execute 1000 instructions\n", prog_name);
    printf("  %s -f kernel.bin     Load and execute binary\n", prog_name);
    printf("  %s -e kernel.elf     Load and execute ELF kernel\n", prog_name);
    printf("  %s -e xv6.elf --dtb 0x87000000  Load xv6 with DTB\n", prog_name);
}

// 執行測試
static int run_tests(void) {
    printf("=== Running RISC-V Emulator Tests ===\n");
    
    // 建立記憶體
    printf("Creating memory: size=%llu, base=0x%08x\n", (unsigned long long)RAM_SIZE, RAM_BASE);
    g_mem = memory_create(RAM_SIZE, RAM_BASE);
    if (!g_mem) {
        fprintf(stderr, "Failed to create memory\n");
        return EXIT_FAILURE;
    }
    
    printf("Memory created successfully at %p\n", (void*)g_mem);
    printf("Memory RAM at %p\n", (void*)g_mem->ram);
    
    // 檢查記憶體是否正確初始化
    if (!g_mem->ram) {
        fprintf(stderr, "Memory RAM not allocated\n");
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    // 建立 CPU
    g_cpu = cpu_create();
    if (!g_cpu) {
        fprintf(stderr, "Failed to create CPU\n");
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    // 測試 1: CPU 建立與重置
    printf("Test 1: CPU creation and reset... ");
    cpu_reset(g_cpu);
    if (g_cpu->pc == 0x80000000) {
        printf("PASS\n");
    } else {
        printf("FAIL (PC = 0x%016lx)\n", g_cpu->pc);
        return EXIT_FAILURE;
    }
    
    // 測試 2: 暫存器讀寫
    printf("Test 2: Register read/write... ");
    cpu_write_gpr(g_cpu, 1, 0x123456789abcdef0ULL);
    u64 value = cpu_read_gpr(g_cpu, 1);
    if (value == 0x123456789abcdef0ULL) {
        printf("PASS\n");
    } else {
        printf("FAIL (got 0x%016lx)\n", value);
        return EXIT_FAILURE;
    }
    
    // 測試 3: x0 唯讀
    printf("Test 3: x0 is read-only... ");
    cpu_write_gpr(g_cpu, 0, 0xffffffffffffffffULL);
    value = cpu_read_gpr(g_cpu, 0);
    if (value == 0) {
        printf("PASS\n");
    } else {
        printf("FAIL (got 0x%016lx)\n", value);
        return EXIT_FAILURE;
    }
    
    // 測試 4: CSR 讀寫
    printf("Test 4: CSR read/write... ");
    cpu_write_csr(g_cpu, CSR_MTVEC, 0x1000);
    value = cpu_read_csr(g_cpu, CSR_MTVEC);
    if (value == 0x1000) {
        printf("PASS\n");
    } else {
        printf("FAIL (got 0x%016lx)\n", value);
        return EXIT_FAILURE;
    }
    
    // 測試 5: 指令執行
    printf("Test 5: Instruction execution... ");
    
    // 載入簡單的測試指令序列到記憶體
    // addi x1, x0, 42
    // addi x2, x0, 100
    // add x3, x1, x2
    u32 test_code[] = {
        0x02a00093,  // addi x1, x0, 42
        0x06400113,  // addi x2, x0, 100
        0x002081b3   // add x3, x1, x2
    };
    
    // 寫入記憶體
    for (int i = 0; i < 3; i++) {
        paddr_write32(g_mem, 0x80000000 + i * 4, test_code[i]);
    }
    
    // 執行指令
    cpu_reset(g_cpu);
    for (int i = 0; i < 3; i++) {
        cpu_execute_one(g_cpu, g_mem);
    }
    
    // 檢查結果
    u64 x1 = cpu_read_gpr(g_cpu, 1);
    u64 x2 = cpu_read_gpr(g_cpu, 2);
    u64 x3 = cpu_read_gpr(g_cpu, 3);
    
    if (x1 == 42 && x2 == 100 && x3 == 142) {
        printf("PASS (x1=%lu, x2=%lu, x3=%lu)\n", x1, x2, x3);
    } else {
        printf("FAIL (x1=%lu, x2=%lu, x3=%lu)\n", x1, x2, x3);
        return EXIT_FAILURE;
    }
    
    printf("\n=== All tests passed! ===\n");
    
    // 清理
    cpu_destroy(g_cpu);
    memory_destroy(g_mem);
    g_cpu = NULL;
    g_mem = NULL;
    
    return EXIT_SUCCESS;
}

// 載入 ELF 檔案
static int load_elf_file(const char *filename, uint64_t dtb_addr) {
    printf("Loading ELF file: %s\n", filename);
    
    // 建立記憶體
    g_mem = memory_create(RAM_SIZE, RAM_BASE);
    if (!g_mem) {
        fprintf(stderr, "Failed to create memory\n");
        return EXIT_FAILURE;
    }
    
    // 建立 CPU
    g_cpu = cpu_create();
    if (!g_cpu) {
        fprintf(stderr, "Failed to create CPU\n");
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    // 重置 CPU
    cpu_reset(g_cpu);
    
    // 載入 DTB
    printf("Loading DTB at address 0x%016llx\n", (unsigned long long)dtb_addr);
    if (!dtb_load_default(g_mem, dtb_addr)) {
        fprintf(stderr, "Failed to load DTB\n");
        cpu_destroy(g_cpu);
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    // 建立 ELF 載入器
    ElfLoader *loader = elf_loader_create(filename);
    if (!loader) {
        fprintf(stderr, "Failed to create ELF loader\n");
        cpu_destroy(g_cpu);
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    // 載入 ELF 檔案
    ElfError err = elf_loader_load(loader);
    if (err != ELF_OK) {
        fprintf(stderr, "Failed to load ELF file: %s\n", elf_error_string(err));
        elf_loader_destroy(loader);
        cpu_destroy(g_cpu);
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    // 傾印 ELF 標頭
    elf_dump_header(&loader->ehdr);
    
    // 傾印程式標頭
    for (int i = 0; i < loader->ehdr.e_phnum; i++) {
        elf_dump_program_header(&loader->phdrs[i], i);
    }
    
    // 將 ELF 載入到記憶體
    err = elf_loader_load_into_memory(loader, g_mem);
    if (err != ELF_OK) {
        fprintf(stderr, "Failed to load ELF into memory: %s\n", elf_error_string(err));
        elf_loader_destroy(loader);
        cpu_destroy(g_cpu);
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    // 設定 CPU 進入點
    g_cpu->pc = loader->entry_point;
    
    // 設定暫存器 (xv6 啟動約定)
    // a0 = hart ID (0)
    // a1 = DTB 實體位址
    cpu_write_gpr(g_cpu, 10, 0);          // a0 = hart ID
    cpu_write_gpr(g_cpu, 11, dtb_addr);   // a1 = DTB address
    
    printf("ELF loaded successfully\n");
    printf("Entry point: 0x%016llx\n", (unsigned long long)loader->entry_point);
    printf("PC set to: 0x%016lx\n", g_cpu->pc);
    printf("a0 (hart ID): 0\n");
    printf("a1 (DTB addr): 0x%016llx\n", (unsigned long long)dtb_addr);
    
    // 清理 ELF 載入器
    elf_loader_destroy(loader);
    
    return EXIT_SUCCESS;
}

// 載入二進位檔案
static int load_binary_file(const char *filename) {
    printf("Loading binary file: %s\n", filename);
    
    // 建立記憶體
    g_mem = memory_create(RAM_SIZE, RAM_BASE);
    if (!g_mem) {
        fprintf(stderr, "Failed to create memory\n");
        return EXIT_FAILURE;
    }
    
    // 建立 CPU
    g_cpu = cpu_create();
    if (!g_cpu) {
        fprintf(stderr, "Failed to create CPU\n");
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    // 重置 CPU
    cpu_reset(g_cpu);
    
    // 開啟檔案
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        perror("Failed to open binary file");
        cpu_destroy(g_cpu);
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    // 讀取檔案大小
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    
    // 讀取檔案內容到記憶體
    uint8_t *buffer = malloc(file_size);
    if (!buffer) {
        fprintf(stderr, "Failed to allocate buffer\n");
        fclose(fp);
        cpu_destroy(g_cpu);
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    size_t bytes_read = fread(buffer, 1, file_size, fp);
    if (bytes_read != (size_t)file_size) {
        fprintf(stderr, "Failed to read binary file (read %zu of %ld bytes)\n", bytes_read, file_size);
        free(buffer);
        fclose(fp);
        cpu_destroy(g_cpu);
        memory_destroy(g_mem);
        return EXIT_FAILURE;
    }
    
    fclose(fp);
    
    // 寫入記憶體 (從 0x80000000 開始)
    for (long i = 0; i < file_size; i++) {
        if (paddr_write8(g_mem, 0x80000000 + i, buffer[i]) != MEM_OK) {
            fprintf(stderr, "Failed to write to memory at 0x%08lx\n", 0x80000000 + i);
            free(buffer);
            cpu_destroy(g_cpu);
            memory_destroy(g_mem);
            return EXIT_FAILURE;
        }
    }
    
    free(buffer);
    
    printf("Binary loaded successfully (%ld bytes)\n", file_size);
    printf("PC set to: 0x%016lx\n", g_cpu->pc);
    
    return EXIT_SUCCESS;
}

// 執行模擬器
static int run_simulator(int inst_count, bool dump_regs, bool dump_csrs, bool trace) {
    if (!g_cpu || !g_mem) {
        fprintf(stderr, "CPU or memory not initialized\n");
        return EXIT_FAILURE;
    }
    
    printf("Starting simulation...\n");
    printf("Initial PC: 0x%016lx\n", g_cpu->pc);
    
    // 設定追蹤模式
    if (trace) {
        printf("Instruction tracing enabled\n");
        // 這裡可以設定 CPU 的追蹤標誌
    }
    
    // 執行指令
    clock_t start_time = clock();
    int executed = 0;
    
    for (int i = 0; i < inst_count || inst_count == 0; i++) {
        // 執行一條指令
        int result = cpu_execute_one(g_cpu, g_mem);
        if (result != 0) {
            printf("CPU execution stopped with result: %d\n", result);
            break;
        }
        
        executed++;
        
        // 顯示追蹤資訊
        if (trace && (executed % 1000 == 0 || executed <= 10)) {
            printf("Inst %d: PC=0x%016lx\n", executed, g_cpu->pc);
        }
        
        // 檢查是否應該停止
        if (inst_count == 0 && executed >= 1000000) {
            printf("Reached maximum instruction count (1,000,000)\n");
            break;
        }
    }
    
    clock_t end_time = clock();
    double elapsed = (double)(end_time - start_time) / CLOCKS_PER_SEC;
    
    printf("\nSimulation completed\n");
    printf("Instructions executed: %d\n", executed);
    printf("Elapsed time: %.3f seconds\n", elapsed);
    printf("Performance: %.1f KIPS\n", executed / elapsed / 1000.0);
    
    // 傾印暫存器
    if (dump_regs) {
        printf("\n=== Register Dump ===\n");
        for (int i = 0; i < 32; i++) {
            u64 value = cpu_read_gpr(g_cpu, i);
            const char *reg_name = (i == 0) ? "zero" :
                                  (i == 1) ? "ra" :
                                  (i == 2) ? "sp" :
                                  (i == 3) ? "gp" :
                                  (i == 4) ? "tp" :
                                  (i == 5) ? "t0" :
                                  (i == 6) ? "t1" :
                                  (i == 7) ? "t2" :
                                  (i == 8) ? "s0" :
                                  (i == 9) ? "s1" :
                                  (i == 10) ? "a0" :
                                  (i == 11) ? "a1" :
                                  (i == 12) ? "a2" :
                                  (i == 13) ? "a3" :
                                  (i == 14) ? "a4" :
                                  (i == 15) ? "a5" :
                                  (i == 16) ? "a6" :
                                  (i == 17) ? "a7" :
                                  (i == 18) ? "s2" :
                                  (i == 19) ? "s3" :
                                  (i == 20) ? "s4" :
                                  (i == 21) ? "s5" :
                                  (i == 22) ? "s6" :
                                  (i == 23) ? "s7" :
                                  (i == 24) ? "s8" :
                                  (i == 25) ? "s9" :
                                  (i == 26) ? "s10" :
                                  (i == 27) ? "s11" :
                                  (i == 28) ? "t3" :
                                  (i == 29) ? "t4" :
                                  (i == 30) ? "t5" : "t6";
            printf("x%2d (%4s): 0x%016lx\n", i, reg_name, value);
        }
    }
    
    // 傾印 CSR
    if (dump_csrs) {
        printf("\n=== CSR Dump ===\n");
        // 這裡可以添加 CSR 傾印邏輯
    }
    
    return EXIT_SUCCESS;
}

// 主函數
int main(int argc, char *argv[]) {
    // 命令列選項
    bool run_tests_flag = false;
    bool dump_regs = false;
    bool dump_csrs = false;
    bool trace = false;
    int inst_count = 0;
    const char *binary_file = NULL;
    const char *elf_file = NULL;
    uint64_t dtb_addr = 0x87000000; // 預設 DTB 位址
    
    // 長選項
    static struct option long_options[] = {
        {"help", no_argument, 0, 'h'},
        {"verbose", no_argument, 0, 'v'},
        {"debug", no_argument, 0, 'd'},
        {"test", no_argument, 0, 't'},
        {"inst", required_argument, 0, 'i'},
        {"file", required_argument, 0, 'f'},
        {"elf", required_argument, 0, 'e'},
        {"dtb", required_argument, 0, 0},
        {"dump-regs", no_argument, 0, 0},
        {"dump-csrs", no_argument, 0, 0},
        {"trace", no_argument, 0, 0},
        {0, 0, 0, 0}
    };
    
    // 解析命令列選項
    int opt;
    int option_index = 0;
    while ((opt = getopt_long(argc, argv, "hvdt:i:f:e:", long_options, &option_index)) != -1) {
        switch (opt) {
            case 'h':
                print_usage(argv[0]);
                return EXIT_SUCCESS;
            case 'v':
                g_log_level = LOG_DEBUG;
                break;
            case 'd':
                g_log_level = LOG_DEBUG;
                break;
            case 't':
                run_tests_flag = true;
                break;
            case 'i':
                inst_count = atoi(optarg);
                if (inst_count <= 0) {
                    fprintf(stderr, "Invalid instruction count: %s\n", optarg);
                    return EXIT_FAILURE;
                }
                break;
            case 'f':
                binary_file = optarg;
                break;
            case 'e':
                elf_file = optarg;
                break;
            case 0:
                // 長選項
                if (strcmp(long_options[option_index].name, "dump-regs") == 0) {
                    dump_regs = true;
                } else if (strcmp(long_options[option_index].name, "dump-csrs") == 0) {
                    dump_csrs = true;
                } else if (strcmp(long_options[option_index].name, "trace") == 0) {
                    trace = true;
                } else if (strcmp(long_options[option_index].name, "dtb") == 0) {
                    dtb_addr = strtoull(optarg, NULL, 0);
                }
                break;
            default:
                print_usage(argv[0]);
                return EXIT_FAILURE;
        }
    }
    
    // 顯示標題
    printf("========================================\n");
    printf("RISC-V 64 Emulator - Reference NJU NEMU\n");
    printf("Build: %s %s\n", __DATE__, __TIME__);
    printf("========================================\n\n");
    
    // 執行測試
    if (run_tests_flag) {
        return run_tests();
    }
    
    // 載入 ELF 檔案
    if (elf_file) {
        int result = load_elf_file(elf_file, dtb_addr);
        if (result != EXIT_SUCCESS) {
            return result;
        }
        
        // 執行模擬器
        return run_simulator(inst_count, dump_regs, dump_csrs, trace);
    }
    
    // 載入二進位檔案
    if (binary_file) {
        int result = load_binary_file(binary_file);
        if (result != EXIT_SUCCESS) {
            return result;
        }
        
        // 執行模擬器
        return run_simulator(inst_count, dump_regs, dump_csrs, trace);
    }
    
    // 如果沒有指定檔案，執行預設測試
    if (!binary_file && !elf_file && inst_count == 0) {
        printf("No file specified, running built-in tests...\n\n");
        return run_tests();
    }
    
    // 如果只有指定指令數量，需要先載入預設程式
    if (inst_count > 0 && !binary_file && !elf_file) {
        fprintf(stderr, "Error: Need to specify a file with -f or -e when using -i\n");
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }
    
    // 清理
    if (g_cpu) {
        cpu_destroy(g_cpu);
    }
    
    if (g_mem) {
        memory_destroy(g_mem);
    }
    
    return EXIT_SUCCESS;
}
