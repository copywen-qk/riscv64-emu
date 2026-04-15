#ifndef MMU_H
#define MMU_H

#include "common.h"

// SV39 虛擬記憶體配置
#define SV39_VPN_BITS 9
#define SV39_PPN_BITS 44
#define SV39_PAGE_BITS 12

#define SV39_LEVELS 3
#define SV39_PTES_PER_PT (1 << SV39_VPN_BITS)  // 512 個 PTE 每個頁表

// 頁面大小
#define PAGE_SIZE (1 << SV39_PAGE_BITS)  // 4KB
#define PAGE_MASK (PAGE_SIZE - 1)

// 虛擬位址配置 (SV39)
// 63-39: 符號擴展
// 38-30: VPN[2] (第 2 級)
// 29-21: VPN[1] (第 1 級)
// 20-12: VPN[0] (第 0 級)
// 11-0:  頁內偏移

// 實體位址配置
// 55-12: PPN[2:0]
// 11-0:  頁內偏移

// 頁表項 (PTE) 位元定義
#define PTE_V     0x001  // 有效位元
#define PTE_R     0x002  // 可讀
#define PTE_W     0x004  // 可寫
#define PTE_X     0x008  // 可執行
#define PTE_U     0x010  // 使用者模式可存取
#define PTE_G     0x020  // 全域
#define PTE_A     0x040  // 存取過
#define PTE_D     0x080  // 髒位元 (已寫入)
#define PTE_RSW   0x300  // 保留給軟體使用
#define PTE_PPN_SHIFT 10

// 從 PTE 提取 PPN
#define PTE_TO_PPN(pte) (((pte) >> PTE_PPN_SHIFT) & ((1ULL << SV39_PPN_BITS) - 1))

// 從 PTE 建立實體位址
#define PTE_TO_PA(pte, offset) ((PTE_TO_PPN(pte) << SV39_PAGE_BITS) | (offset))

// 從虛擬位址提取 VPN
#define VA_TO_VPN(va, level) (((va) >> (SV39_PAGE_BITS + (level) * SV39_VPN_BITS)) & ((1 << SV39_VPN_BITS) - 1))

// 從虛擬位址提取頁內偏移
#define VA_TO_OFFSET(va) ((va) & PAGE_MASK)

// TLB 條目
typedef struct {
    u64 vpn;           // 虛擬頁號
    u64 ppn;           // 實體頁號
    u8 asid;           // 位址空間識別碼
    u8 permissions;    // 權限位元 (V,R,W,X,U,A,D)
    bool valid;        // 條目有效
    u64 timestamp;     // 最後存取時間
} TLBEntry;

// TLB 配置
#define TLB_SIZE 64
#define TLB_WAYS 4
#define TLB_SETS (TLB_SIZE / TLB_WAYS)

// MMU 狀態
typedef struct {
    // 頁表基底位址 (從 satp CSR)
    u64 satp;
    
    // TLB
    TLBEntry tlb[TLB_SETS][TLB_WAYS];
    u64 tlb_hits;
    u64 tlb_misses;
    u64 tlb_evictions;
    
    // 頁表遍歷統計
    u64 page_walks;
    u64 page_faults;
    
    // 除錯
    bool debug;
} MMUState;

// MMU 函數
MMUState *mmu_create(void);
void mmu_destroy(MMUState *mmu);
void mmu_reset(MMUState *mmu);

// 位址轉換
int mmu_translate(MMUState *mmu, void *mem, u64 vaddr, u64 *paddr, 
                  u8 access_type, PrivilegeLevel priv_level, u8 *permissions);

// TLB 管理
void mmu_tlb_flush(MMUState *mmu);
void mmu_tlb_flush_asid(MMUState *mmu, u8 asid);
void mmu_tlb_invalidate(MMUState *mmu, u64 vaddr);

// 頁表操作
u64 mmu_walk_page_table(MMUState *mmu, void *mem, u64 vaddr, 
                        u8 access_type, PrivilegeLevel priv_level, u8 *permissions);

// 除錯
void mmu_dump_stats(const MMUState *mmu);
void mmu_dump_tlb(const MMUState *mmu);

// 輔助函數
bool mmu_check_permissions(u8 pte_perms, u8 access_type, PrivilegeLevel priv_level);
u8 mmu_get_access_type(bool is_read, bool is_write, bool is_exec);
const char *mmu_access_type_str(u8 access_type);

#endif // MMU_H