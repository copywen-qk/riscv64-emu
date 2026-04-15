#include "mmu.h"
#include "memory.h"
#include <stdlib.h>
#include <string.h>

// 建立 MMU
MMUState *mmu_create(void) {
    MMUState *mmu = (MMUState *)calloc(1, sizeof(MMUState));
    if (!mmu) {
        FATAL("Failed to allocate MMU state");
    }
    
    // 初始化 TLB
    for (int i = 0; i < TLB_SETS; i++) {
        for (int j = 0; j < TLB_WAYS; j++) {
            mmu->tlb[i][j].valid = false;
            mmu->tlb[i][j].timestamp = 0;
        }
    }
    
    // 初始化統計
    mmu->tlb_hits = 0;
    mmu->tlb_misses = 0;
    mmu->tlb_evictions = 0;
    mmu->page_walks = 0;
    mmu->page_faults = 0;
    mmu->debug = false;
    
    INFO("MMU created with %d sets x %d ways TLB", TLB_SETS, TLB_WAYS);
    return mmu;
}

// 銷毀 MMU
void mmu_destroy(MMUState *mmu) {
    if (mmu) {
        free(mmu);
        INFO("MMU destroyed");
    }
}

// 重置 MMU
void mmu_reset(MMUState *mmu) {
    if (!mmu) return;
    
    // 清除 TLB
    mmu_tlb_flush(mmu);
    
    // 重置統計
    mmu->tlb_hits = 0;
    mmu->tlb_misses = 0;
    mmu->tlb_evictions = 0;
    mmu->page_walks = 0;
    mmu->page_faults = 0;
    mmu->satp = 0;
    
    INFO("MMU reset");
}

// 取得存取類型
u8 mmu_get_access_type(bool is_read, bool is_write, bool is_exec) {
    if (is_read) return 1;
    if (is_write) return 2;
    if (is_exec) return 4;
    return 0;
}

// 存取類型字串
const char *mmu_access_type_str(u8 access_type) {
    switch (access_type) {
        case 1: return "read";
        case 2: return "write";
        case 4: return "execute";
        default: return "unknown";
    }
}

// 檢查權限
bool mmu_check_permissions(u8 pte_perms, u8 access_type, PrivilegeLevel priv_level) {
    // 檢查有效位元
    if (!(pte_perms & PTE_V)) {
        return false;
    }
    
    // 檢查使用者權限
    bool is_user = (priv_level == PRIV_U);
    if (is_user && !(pte_perms & PTE_U)) {
        return false;  // 使用者模式嘗試存取超級使用者頁面
    }
    if (!is_user && (pte_perms & PTE_U)) {
        return false;  // 超級使用者模式嘗試存取使用者頁面 (取決於配置)
    }
    
    // 檢查存取權限
    switch (access_type) {
        case 1:  // 讀取
            if (!(pte_perms & PTE_R)) return false;
            break;
        case 2:  // 寫入
            if (!(pte_perms & PTE_W)) return false;
            // 檢查髒位元
            if (!(pte_perms & PTE_D)) return false;
            break;
        case 4:  // 執行
            if (!(pte_perms & PTE_X)) return false;
            break;
        default:
            return false;
    }
    
    return true;
}

// TLB 查詢
static bool mmu_tlb_lookup(MMUState *mmu, u64 vaddr, u8 asid, 
                           u64 *ppn, u8 *permissions) {
    u64 vpn = vaddr >> SV39_PAGE_BITS;
    u32 set_index = vpn % TLB_SETS;
    
    for (int i = 0; i < TLB_WAYS; i++) {
        TLBEntry *entry = &mmu->tlb[set_index][i];
        
        if (entry->valid && entry->vpn == vpn && 
            (entry->asid == asid || entry->asid == 0)) {  // 全域條目
            *ppn = entry->ppn;
            *permissions = entry->permissions;
            entry->timestamp = mmu->page_walks;  // 更新時間戳
            mmu->tlb_hits++;
            
            if (mmu->debug) {
                DEBUG("TLB hit: vaddr=0x%016lx, vpn=0x%lx, ppn=0x%lx, perms=0x%02x",
                      vaddr, vpn, *ppn, *permissions);
            }
            return true;
        }
    }
    
    mmu->tlb_misses++;
    
    if (mmu->debug) {
        DEBUG("TLB miss: vaddr=0x%016lx, vpn=0x%lx", vaddr, vpn);
    }
    return false;
}

// TLB 更新
static void mmu_tlb_update(MMUState *mmu, u64 vaddr, u64 ppn, 
                           u8 asid, u8 permissions) {
    u64 vpn = vaddr >> SV39_PAGE_BITS;
    u32 set_index = vpn % TLB_SETS;
    
    // 尋找空槽或 LRU 條目
    int lru_index = 0;
    u64 lru_time = mmu->tlb[set_index][0].timestamp;
    
    for (int i = 0; i < TLB_WAYS; i++) {
        TLBEntry *entry = &mmu->tlb[set_index][i];
        
        if (!entry->valid) {
            // 找到空槽
            entry->vpn = vpn;
            entry->ppn = ppn;
            entry->asid = asid;
            entry->permissions = permissions;
            entry->valid = true;
            entry->timestamp = mmu->page_walks;
            
            if (mmu->debug) {
                DEBUG("TLB insert: set=%u, way=%u, vpn=0x%lx, ppn=0x%lx", 
                      set_index, i, vpn, ppn);
            }
            return;
        }
        
        // 追蹤 LRU
        if (entry->timestamp < lru_time) {
            lru_time = entry->timestamp;
            lru_index = i;
        }
    }
    
    // 替換 LRU 條目
    TLBEntry *entry = &mmu->tlb[set_index][lru_index];
    entry->vpn = vpn;
    entry->ppn = ppn;
    entry->asid = asid;
    entry->permissions = permissions;
    entry->valid = true;
    entry->timestamp = mmu->page_walks;
    mmu->tlb_evictions++;
    
    if (mmu->debug) {
        DEBUG("TLB evict: set=%u, way=%u, vpn=0x%lx, ppn=0x%lx", 
              set_index, lru_index, vpn, ppn);
    }
}

// 頁表遍歷
u64 mmu_walk_page_table(MMUState *mmu, void *mem_ptr, u64 vaddr, 
                        u8 access_type, PrivilegeLevel priv_level, u8 *permissions) {
    if (!mmu || !mem_ptr) {
        return 0;
    }
    
    Memory *mem = (Memory *)mem_ptr;
    
    // 避免未使用參數警告
    (void)access_type;
    (void)priv_level;
    
    mmu->page_walks++;
    
    // 從 satp 提取資訊
    u64 mode = (mmu->satp >> 60) & 0xF;  // 位址轉換模式
    u64 asid = (mmu->satp >> 44) & 0xFFFF;  // ASID
    u64 root_ppn = mmu->satp & ((1ULL << 44) - 1);  // 根頁表 PPN
    
    if (mode == 0) {
        // Bare 模式：直接映射
        *permissions = PTE_V | PTE_R | PTE_W | PTE_X | PTE_A | PTE_D;
        return vaddr;
    }
    
    if (mode != 8 && mode != 9) {
        // 不支援的模式
        WARN("Unsupported MMU mode: %lu", mode);
        return 0;
    }
    
    // SV39 或 SV48 頁表遍歷
    u64 vpn[3];
    vpn[2] = VA_TO_VPN(vaddr, 2);
    vpn[1] = VA_TO_VPN(vaddr, 1);
    vpn[0] = VA_TO_VPN(vaddr, 0);
    
    u64 pte_addr = root_ppn << SV39_PAGE_BITS;
    u64 pte = 0;
    
    if (mmu->debug) {
        DEBUG("Page walk start: vaddr=0x%016lx, root_ppn=0x%lx, asid=%lu", 
              vaddr, root_ppn, asid);
        DEBUG("VPN[2]=0x%lx, VPN[1]=0x%lx, VPN[0]=0x%lx", vpn[2], vpn[1], vpn[0]);
    }
    
    // 三級頁表遍歷
    for (int level = 2; level >= 0; level--) {
        // 計算 PTE 位址
        pte_addr += vpn[level] * sizeof(u64);
        
        // 讀取 PTE
        MemoryError err = paddr_read64(mem, pte_addr, &pte);
        if (err != MEM_OK) {
            if (mmu->debug) {
                DEBUG("Page walk error: failed to read PTE at 0x%016lx", pte_addr);
            }
            return 0;
        }
        
        if (mmu->debug) {
            DEBUG("Level %d: pte_addr=0x%016lx, pte=0x%016lx", 
                  level, pte_addr, pte);
        }
        
        // 檢查有效位元
        if (!(pte & PTE_V)) {
            if (mmu->debug) {
                DEBUG("Page walk: invalid PTE at level %d", level);
            }
            return 0;
        }
        
        // 檢查是否為葉節點 (R, W, 或 X 位元設定)
        if (pte & (PTE_R | PTE_W | PTE_X)) {
            // 葉節點 PTE
            if (level > 0) {
                // 檢查是否為超大頁面
                u64 ppn = PTE_TO_PPN(pte);
                
                // 計算實體位址
                u64 offset = VA_TO_OFFSET(vaddr);
                u64 pa = (ppn << SV39_PAGE_BITS) | offset;
                
                // 合併剩餘的 VPN 位元
                for (int l = level - 1; l >= 0; l--) {
                    pa |= (vpn[l] << (SV39_PAGE_BITS + l * SV39_VPN_BITS));
                }
                
                *permissions = (u8)(pte & 0xFF);
                
                if (mmu->debug) {
                    DEBUG("Leaf PTE at level %d: ppn=0x%lx, perms=0x%02x, pa=0x%016lx",
                          level, ppn, *permissions, pa);
                }
                
                // 更新 TLB
                mmu_tlb_update(mmu, vaddr, ppn, (u8)asid, *permissions);
                
                return pa;
            } else {
                // 4KB 頁面
                u64 ppn = PTE_TO_PPN(pte);
                u64 offset = VA_TO_OFFSET(vaddr);
                u64 pa = (ppn << SV39_PAGE_BITS) | offset;
                
                *permissions = (u8)(pte & 0xFF);
                
                if (mmu->debug) {
                    DEBUG("4KB page: ppn=0x%lx, perms=0x%02x, pa=0x%016lx",
                          ppn, *permissions, pa);
                }
                
                // 更新 TLB
                mmu_tlb_update(mmu, vaddr, ppn, (u8)asid, *permissions);
                
                return pa;
            }
        }
        
        // 非葉節點：繼續遍歷下一級
        pte_addr = PTE_TO_PPN(pte) << SV39_PAGE_BITS;
    }
    
    // 不應到達這裡
    WARN("Page walk failed to find leaf PTE");
    return 0;
}

// 位址轉換
int mmu_translate(MMUState *mmu, void *mem_ptr, u64 vaddr, u64 *paddr, 
                  u8 access_type, PrivilegeLevel priv_level, u8 *permissions) {
    if (!mmu || !mem_ptr || !paddr || !permissions) {
        return -1;
    }
    
    Memory *mem = (Memory *)mem_ptr;
    
    // 檢查 satp 模式
    u64 mode = (mmu->satp >> 60) & 0xF;
    if (mode == 0) {
        // Bare 模式：直接映射
        *paddr = vaddr;
        *permissions = PTE_V | PTE_R | PTE_W | PTE_X | PTE_A | PTE_D;
        return 0;
    }
    
    // 從 satp 提取 ASID
    u8 asid = (u8)((mmu->satp >> 44) & 0xFF);
    
    // 嘗試 TLB 查詢
    u64 ppn;
    u8 perms;
    if (mmu_tlb_lookup(mmu, vaddr, asid, &ppn, &perms)) {
        // 檢查權限
        if (mmu_check_permissions(perms, access_type, priv_level)) {
            *paddr = (ppn << SV39_PAGE_BITS) | VA_TO_OFFSET(vaddr);
            *permissions = perms;
            
            // 更新存取位元 (如果需要)
            if (!(perms & PTE_A)) {
                // 需要更新 PTE 中的 A 位元
                // 注意：這需要實際修改頁表，這裡只記錄
                if (mmu->debug) {
                    DEBUG("Setting accessed bit for vaddr=0x%016lx", vaddr);
                }
            }
            
            if (access_type == 2 && !(perms & PTE_D)) {  // 寫入
                // 需要更新 PTE 中的 D 位元
                if (mmu->debug) {
                    DEBUG("Setting dirty bit for vaddr=0x%016lx", vaddr);
                }
            }
            
            return 0;
        } else {
            // 權限錯誤
            if (mmu->debug) {
                DEBUG("Permission error: vaddr=0x%016lx, access=%s, perms=0x%02x",
                      vaddr, mmu_access_type_str(access_type), perms);
            }
            return -3;  // 權限錯誤
        }
    }
    
    // TLB 未命中：執行頁表遍歷
    u64 pa = mmu_walk_page_table(mmu, mem, vaddr, access_type, priv_level, permissions);
    if (pa == 0) {
        mmu->page_faults++;
        
        if (mmu->debug) {
            DEBUG("Page fault: vaddr=0x%016lx, access=%s", 
                  vaddr, mmu_access_type_str(access_type));
        }
        return -2;  // 頁面錯誤
    }
    
    // 檢查權限
    if (!mmu_check_permissions(*permissions, access_type, priv_level)) {
        if (mmu->debug) {
            DEBUG("Permission error after page walk: vaddr=0x%016lx, access=%s, perms=0x%02x",
                  vaddr, mmu_access_type_str(access_type), *permissions);
        }
        return -3;  // 權限錯誤
    }
    
    *paddr = pa;
    return 0;
}

// 清除整個 TLB
void mmu_tlb_flush(MMUState *mmu) {
    if (!mmu) return;
    
    for (int i = 0; i < TLB_SETS; i++) {
        for (int j = 0; j < TLB_WAYS; j++) {
            mmu->tlb[i][j].valid = false;
        }
    }
    
    INFO("TLB flushed");
}

// 清除指定 ASID 的 TLB 條目
void mmu_tlb_flush_asid(MMUState *mmu, u8 asid) {
    if (!mmu) return;
    
    int count = 0;
    for (int i = 0; i < TLB_SETS; i++) {
        for (int j = 0; j < TLB_WAYS; j++) {
            if (mmu->tlb[i][j].valid && mmu->tlb[i][j].asid == asid) {
                mmu->tlb[i][j].valid = false;
                count++;
            }
        }
    }
    
    if (count > 0) {
        DEBUG("TLB flushed %d entries for ASID %u", count, asid);
    }
}

// 使指定虛擬位址的 TLB 條目無效
void mmu_tlb_invalidate(MMUState *mmu, u64 vaddr) {
    if (!mmu) return;
    
    u64 vpn = vaddr >> SV39_PAGE_BITS;
    u32 set_index = vpn % TLB_SETS;
    
    int count = 0;
    for (int i = 0; i < TLB_WAYS; i++) {
        if (mmu->tlb[set_index][i].valid && mmu->tlb[set_index][i].vpn == vpn) {
            mmu->tlb[set_index][i].valid = false;
            count++;
        }
    }
    
    if (count > 0 && mmu->debug) {
        DEBUG("TLB invalidated %d entries for vaddr=0x%016lx", count, vaddr);
    }
}

// 傾印統計資訊
void mmu_dump_stats(const MMUState *mmu) {
    if (!mmu) return;
    
    printf("=== MMU Statistics ===\n");
    printf("TLB hits:        %lu\n", mmu->tlb_hits);
    printf("TLB misses:      %lu\n", mmu->tlb_misses);
    printf("TLB evictions:   %lu\n", mmu->tlb_evictions);
    printf("Page walks:      %lu\n", mmu->page_walks);
    printf("Page faults:     %lu\n", mmu->page_faults);
    
    if (mmu->tlb_hits + mmu->tlb_misses > 0) {
        double hit_rate = (double)mmu->tlb_hits / (mmu->tlb_hits + mmu->tlb_misses) * 100.0;
        printf("TLB hit rate:    %.2f%%\n", hit_rate);
    }
}

// 傾印 TLB 內容
void mmu_dump_tlb(const MMUState *mmu) {
    if (!mmu) return;
    
    printf("=== TLB Contents (%d sets x %d ways) ===\n", TLB_SETS, TLB_WAYS);
    printf("Set  Way  Valid  VPN           PPN           ASID  Perms  Age\n");
    printf("---- ---- ----- ------------- ------------- ----- ------ ----\n");
    
    for (int i = 0; i < TLB_SETS; i++) {
        for (int j = 0; j < TLB_WAYS; j++) {
            const TLBEntry *entry = &mmu->tlb[i][j];
            if (entry->valid) {
                printf("%4d %4d   yes   0x%011lx 0x%011lx %5u 0x%04x %4lu\n",
                       i, j, entry->vpn, entry->ppn, entry->asid, 
                       entry->permissions, mmu->page_walks - entry->timestamp);
            }
        }
    }
}