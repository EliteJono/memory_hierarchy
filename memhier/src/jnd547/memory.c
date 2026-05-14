#include "config.h"
#include "memory.h"



state s;
config c;

void state_init() {
    if (c.has_tlb == 'y') {
        s.tlb_sets = calloc(c.tlb_num_sets, sizeof(set));

        for (int i = 0; i < c.tlb_num_sets; i++) {
            s.tlb_sets[i].cur_size = 0;
            s.tlb_sets[i].ways = calloc(c.tlb_set_size, sizeof(line));
            s.tlb_sets[i].lru = calloc(c.tlb_set_size, sizeof(int));

            // LRU based on way index
            for (int j = 0; j < c.tlb_set_size; j++) {
                s.tlb_sets[i].lru[j] = j;
            }
        }
    }


    if (c.has_vaddr == 'y') {
        s.pt = calloc(c.pt_vpages, sizeof(entry));
        s.ppn_to_vpn = calloc(c.pt_ppages, sizeof(int));
        s.pt_lru = calloc(c.pt_ppages, sizeof(int));
        s.seen_blocks = calloc(c.pt_ppages, sizeof(pt_inputs));

        // LRU based on PPN
        for (int i = 0; i < c.pt_ppages; i++) {
            s.pt_lru[i] = i;
            s.seen_blocks[i].blocks = calloc(1, sizeof(uint64_t));
            s.seen_blocks[i].size = 1;
        }
    }


    s.dcache_sets = calloc(c.dcache_num_sets, sizeof(set));

    for (int i = 0; i < c.dcache_num_sets; i++) {
        s.dcache_sets[i].cur_size = 0;
        s.dcache_sets[i].ways = calloc(c.dcache_set_size, sizeof(line));
        s.dcache_sets[i].lru = calloc(c.dcache_set_size, sizeof(int));

        // LRU based on way index
        for (int j = 0; j < c.dcache_set_size; j++) {
            s.dcache_sets[i].lru[j] = j;
        }
    }
    

    if (c.has_l2cache == 'y') {
        s.l2_sets = calloc(c.l2cache_num_sets, sizeof(set));

        for (int i = 0; i < c.l2cache_num_sets; i++) {
            s.l2_sets[i].cur_size = 0;
            s.l2_sets[i].ways = calloc(c.l2cache_set_size, sizeof(line));
            s.l2_sets[i].lru = calloc(c.l2cache_set_size, sizeof(int));

            // LRU based on way index
            for (int j = 0; j < c.l2cache_set_size; j++) {
                s.l2_sets[i].lru[j] = j;
            }
        }
    }
}


void state_deinit() {
    if (c.has_tlb == 'y') {
        for (int i = 0; i < c.tlb_num_sets; i++) {
            free(s.tlb_sets[i].ways);
            free(s.tlb_sets[i].lru);
        }
        free(s.tlb_sets);
    }

    if (c.has_vaddr == 'y') {
        free(s.pt);
        free(s.ppn_to_vpn);
        free(s.pt_lru);
        for (int i = 0; i < c.pt_ppages; i++) {
            free(s.seen_blocks[i].blocks);
        }
        free(s.seen_blocks);
    }

    for (int i = 0; i < c.dcache_num_sets; i++) {
        free(s.dcache_sets[i].ways);
        free(s.dcache_sets[i].lru); 
    }
    free(s.dcache_sets);

    if (c.has_l2cache == 'y') {
        for (int i = 0; i < c.l2cache_num_sets; i++) {
            free(s.l2_sets[i].ways);
            free(s.l2_sets[i].lru);
        }
        free(s.l2_sets);
    }
}



void update_lru(int* lru, int value, int size) {
    int index = -1;
    if (size == 1) {
        return;
    }

    for (int i = 0; i < size; i++) {
        if (lru[i] == value) {
            index = i;
            break;
        }
    }


    if (index < 0) {
        printf("err upating lru: val not found in lru");
        return;
    }
    else if (index == 0) return;

    int temp = lru[index];
    memmove(lru + 1, lru, index * sizeof(int));
    lru[0] = temp;
}



int check_tlb(addr cur) {
    int ppn = -1;
    int index = cur.index;
    int tag = cur.tag;
    int way;
    
    
    for (way = 0; way < c.tlb_set_size; way++) {
        if (s.tlb_sets[index].ways[way].tag == tag && s.tlb_sets[index].ways[way].valid == 1) {
            ppn = s.tlb_sets[index].ways[way].page_number;
            break;
        } 
    }

    if (ppn != -1) {
        s.tlb_hits += 1;
        add_block(cur, ppn);
        update_lru(s.tlb_sets[index].lru, way, c.tlb_set_size);
        update_lru(s.pt_lru, ppn, c.pt_ppages);
    }
    else {
        s.tlb_misses += 1;
    }

    return ppn;
}


void update_tlb(addr cur, int ppn) {
    int index = cur.index;
    int tag = cur.tag;
    int way;
    if (s.tlb_sets[index].cur_size < c.tlb_set_size) {
        for (way = 0; way < c.tlb_set_size; way++) {
            if (s.tlb_sets[index].ways[way].valid == 0) {
                s.tlb_sets[index].ways[way].page_number = ppn;
                s.tlb_sets[index].ways[way].tag = tag;
                s.tlb_sets[index].ways[way].valid = 1;
                break;
            } 
        }
        s.tlb_sets[index].cur_size += 1;
    }
    else {
        way = s.tlb_sets[index].lru[c.tlb_set_size - 1];
        s.tlb_sets[index].ways[way].page_number = ppn;
        s.tlb_sets[index].ways[way].tag = tag;
        s.tlb_sets[index].ways[way].valid = 1;
    }
    update_lru(s.tlb_sets[index].lru, way, c.tlb_set_size);
}



int check_pt(addr cur, int *ppn) {
    int vpn = cur.page_num;
    int ret, index;

    s.pt_refs += 1;
    if (s.pt[vpn].valid == 1) {
        *ppn = s.pt[vpn].ppn;
        s.pt_hits += 1;
        
        ret = 0;
    }
    else {
        *ppn = request_page(cur);
        s.pt_faults += 1;
        ret = -1;
    }

    add_block(cur, *ppn);
    if (c.has_tlb == 'y') update_tlb(cur, *ppn);
    update_lru(s.pt_lru, *ppn, c.pt_ppages);
    
    return ret;
}

int request_page(addr cur) {
    int ppn;
    if (s.next_free_page < c.pt_ppages) {
        ppn = s.next_free_page;
        s.next_free_page++;
    }
    else {
        // eviction
        ppn = s.pt_lru[c.pt_ppages - 1];
        for (int i = 0; i < s.seen_blocks[ppn].size; i++) {
            uint64_t temp = s.seen_blocks[ppn].blocks[i];
            for (int j = 0; j < 64; j++) {
                if (temp == 0) break;

                if ((temp & 1)) {
                    uint32_t address = (ppn << c.pt_offset_bits) | (j * c.l2cache_line_size);

                    int l2 = 0;
                    if (c.has_l2cache == 'y') l2 = 1;
                    invalidate_cache(address, l2);
                }

                temp >>= 1;
            }
        } 

        free(s.seen_blocks[ppn].blocks);
        s.seen_blocks[ppn].blocks = calloc(1, sizeof(uint64_t));
        s.seen_blocks[ppn].size = 1;
        int old_vpn = s.ppn_to_vpn[ppn];
        s.pt[old_vpn].valid = 0;
    }
    s.pt[cur.page_num].ppn = ppn;
    s.pt[cur.page_num].valid = 1;
    s.ppn_to_vpn[ppn] = cur.page_num;


    return ppn;
}

void add_block(addr cur, int ppn) {
    int offset = cur.offset;
    int block_num = offset / c.l2cache_line_size;
    int index = block_num / 64;

    if (index >= s.seen_blocks[ppn].size) {
        s.seen_blocks[ppn].blocks = realloc(s.seen_blocks[ppn].blocks, (index + 1) * sizeof(uint64_t));

        for (int i = s.seen_blocks[ppn].size; i < index + 1; i++) {
            s.seen_blocks[ppn].blocks[i] = 0;
        }
        s.seen_blocks[ppn].size = index + 1;
    }

    s.seen_blocks[ppn].blocks[index] |= (1ULL << (block_num % 64)); 
}



int dc_read(addr cur) {
    int found = 0;
    int way;
    for (way = 0; way < c.dcache_set_size; way++) {
        if (s.dcache_sets[cur.index].ways[way].tag == cur.tag && s.dcache_sets[cur.index].ways[way].valid == 1) {
            found = 1;
            s.dc_hits++;
            break;
        }
    }


    if (!found) {
        s.dc_misses++;
        update_dc(cur, 0);
    }
    else {
        update_lru(s.dcache_sets[cur.index].lru, way, c.dcache_set_size);
    }


    return found;
}
int dc_write(addr cur) {
    int found = 0;
    int way;
    for (way = 0; way < c.dcache_set_size; way++) {
        if (s.dcache_sets[cur.index].ways[way].tag == cur.tag && s.dcache_sets[cur.index].ways[way].valid == 1) {
            found = 1;
            s.dc_hits++;

            if (c.dcache_wthrough == 'y') {
                addr temp;
                temp.index = (cur.address >> c.l2cache_offset_bits) & ((1 << c.l2cache_index_bits) - 1);
                temp.tag = (cur.address >> (c.l2cache_index_bits + c.l2cache_offset_bits));
                temp.address = cur.address;

                if (c.has_l2cache == 'y') l2_write(temp);
                else s.main_mem_refs++;
            }
            else {
                s.dcache_sets[cur.index].ways[way].dirty = 1;
            }
            break;
        }
    }


    if (!found) {
        s.dc_misses++;

        if (c.dcache_wthrough == 'n') {
            update_dc(cur, 1);
        }
    }
    else {
        update_lru(s.dcache_sets[cur.index].lru, way, c.dcache_set_size);
    }


    return found;
}





int l2_read(addr cur) {
    int found = 0;
    int way;
    for (way = 0; way < c.l2cache_set_size; way++) {
        if (s.l2_sets[cur.index].ways[way].tag == cur.tag && s.l2_sets[cur.index].ways[way].valid == 1) {
            found = 1;
            s.l2_hits++;
            break;
        }
    }


    if (!found) {
        s.l2_misses++;
        update_l2(cur, 0);
    }
    else {
        update_lru(s.l2_sets[cur.index].lru, way, c.l2cache_set_size);
    }


    return found;
}
int l2_write(addr cur) {
    int found = 0;
    int way;
    for (way = 0; way < c.l2cache_set_size; way++) {
        if (s.l2_sets[cur.index].ways[way].tag == cur.tag && s.l2_sets[cur.index].ways[way].valid == 1) {
            found = 1;
            s.l2_hits++;

            if (c.l2cache_wthrough == 'y') {
                s.main_mem_refs++;
            }
            else {
                s.l2_sets[cur.index].ways[way].dirty = 1;
            }
            break;
        }
    }


    if (!found) {
        s.l2_misses++;

        if (c.l2cache_wthrough == 'n') {
            update_l2(cur, 1);
        }
        else {
            s.main_mem_refs++;
        }
    }
    else {
        update_lru(s.l2_sets[cur.index].lru, way, c.l2cache_set_size);
    }


    return found;
}




void update_dc(addr cur, int dirty) {
    if (c.dcache_wthrough == 'y') dirty = 0;
    int index = cur.index;
    int tag = cur.tag;
    int way = -1;
    if (s.dcache_sets[index].cur_size < c.dcache_set_size) {
        for (way = 0; way < c.dcache_set_size; way++) {
            if (s.dcache_sets[index].ways[way].valid == 0) {
                break;
            } 
        }
        s.dcache_sets[index].cur_size += 1;
    }
    else {
        way = s.dcache_sets[index].lru[c.dcache_set_size - 1];
        if (s.dcache_sets[index].ways[way].dirty) {
            s.dcache_sets[index].ways[way].dirty = 0;

            if (c.has_l2cache == 'y') {
                int evict_tag = s.dcache_sets[index].ways[way].tag;
                int evict_index = index;
                uint64_t full_addr = (evict_tag << (c.dcache_index_bits + c.dcache_offset_bits)) | (evict_index << c.dcache_offset_bits);

                addr temp;
                temp.address = full_addr;
                temp.index = (full_addr >> c.l2cache_offset_bits) & ((1 << c.l2cache_index_bits) - 1);
                temp.tag = (full_addr >> (c.l2cache_index_bits + c.l2cache_offset_bits));
                l2_write(temp);
            }
            else {
                s.main_mem_refs++;
            }
        }
    }

    s.dcache_sets[index].ways[way].tag = tag;
    s.dcache_sets[index].ways[way].valid = 1;
    s.dcache_sets[index].ways[way].dirty = dirty;
    update_lru(s.dcache_sets[index].lru, way, c.dcache_set_size);
}




void update_l2(addr cur, int dirty) {
    if (c.l2cache_wthrough == 'y') dirty = 0;
    int index = cur.index;
    int tag = cur.tag;
    int way = -1;
    if (s.l2_sets[index].cur_size < c.l2cache_set_size) {
        for (way = 0; way < c.l2cache_set_size; way++) {
            if (s.l2_sets[index].ways[way].valid == 0) {
                break;
            } 
        }
        s.l2_sets[index].cur_size += 1;
    }
    else {
        way = s.l2_sets[index].lru[c.l2cache_set_size - 1];
        int evict_tag = s.l2_sets[index].ways[way].tag;
        int evict_index = index;
        uint64_t full_addr = (evict_tag << (c.l2cache_index_bits + c.l2cache_offset_bits)) | (evict_index << c.l2cache_offset_bits);
        for (int i = 0; i < (c.l2cache_line_size / c.dcache_line_size); i++) {
            int offset = i * c.dcache_line_size;
            invalidate_cache((full_addr | offset), 0);
        }

        if (s.l2_sets[index].ways[way].dirty) {
            s.main_mem_refs++;
            s.l2_sets[index].ways[way].dirty = 0;
        }
    }

    s.main_mem_refs++;
    s.l2_sets[index].ways[way].tag = tag;
    s.l2_sets[index].ways[way].valid = 1;
    s.l2_sets[index].ways[way].dirty = dirty;
    update_lru(s.l2_sets[index].lru, way, c.l2cache_set_size);
} 


void invalidate_cache(uint32_t address, int check_l2) {
    int ppn = address >> c.pt_offset_bits;
    int dc_index = (address >> c.dcache_offset_bits) & ((1 << c.dcache_index_bits) - 1);
    int dc_tag = (address >> c.dcache_offset_bits) >> c.dcache_index_bits;
    int l2_index = (address >> c.l2cache_offset_bits) & ((1 << c.l2cache_index_bits) - 1);
    int l2_tag = (address >> c.l2cache_offset_bits) >> c.l2cache_index_bits;

    // printf("invalidating DC line with tag %d and index %d since replacing PPN %d\n", dc_tag, dc_index, ppn);
    for (int i = 0; i < c.dcache_set_size; i++) {
        if (s.dcache_sets[dc_index].ways[i].tag == dc_tag && s.dcache_sets[dc_index].ways[i].valid == 1) {
            s.dcache_sets[dc_index].ways[i].valid = 0;
            if (s.dcache_sets[dc_index].cur_size > 0) s.dcache_sets[dc_index].cur_size--;

            if (s.dcache_sets[dc_index].ways[i].dirty == 1) {
                s.dcache_sets[dc_index].ways[i].dirty = 0;
                addr temp;
                temp.address = address;
                temp.index = l2_index;
                temp.tag = l2_tag;

                if (check_l2) {
                    l2_write(temp);
                }
                else {
                    s.l2_hits++;
                    int way;
                    for (way = 0; way < c.l2cache_set_size; way++) {
                        if (s.l2_sets[l2_index].ways[way].tag == l2_tag && s.l2_sets[l2_index].ways[way].valid == 1) {
                            s.l2_sets[l2_index].ways[way].dirty = 1;
                            break;
                        }
                    }
                }
            }
            break;
        }
    }

    if (check_l2) {
        // printf("invalidating L2 line with tag %d and index %d since replacing PPN %d\n", l2_tag, l2_index, ppn);
        
        for (int i = 0; i < c.l2cache_set_size; i++) {
            if (s.l2_sets[l2_index].ways[i].tag == l2_tag && s.l2_sets[l2_index].ways[i].valid == 1) {
                s.l2_sets[l2_index].ways[i].valid = 0;
                s.l2_sets[l2_index].cur_size--;

                if (s.l2_sets[l2_index].ways[i].dirty == 1) {
                    s.l2_sets[l2_index].ways[i].dirty = 0;
                    s.main_mem_refs++;
                }
                break;
            }
        }
    }


}



int print_config() {
    char buf[20];
    char buf2[20];

    printf("Data TLB contains %d sets.\n", c.tlb_num_sets);
    printf("Each set contains %d entries.\n", c.tlb_set_size);
    printf("Number of bits used for the index is %d.\n\n", c.tlb_index_bits);

    printf("Number of virtual pages is %d.\n", c.pt_vpages);
    printf("Number of physical pages is %d.\n", c.pt_ppages);
    printf("Each page contains %d bytes.\n", c.pt_page_size);
    printf("Number of bits used for the page table index is %d.\n", c.pt_index_bits);
    printf("Number of bits used for the page offset is %d.\n\n", c.pt_offset_bits);

    printf("D-cache contains %d sets.\n", c.dcache_num_sets);
    printf("Each set contains %d entries.\n", c.dcache_set_size);
    printf("Each line is %d bytes.\n", c.dcache_line_size);
    if (c.dcache_wthrough == 'n') {
        printf("The cache uses a write-allocate and write-back policy.\n");
    }
    else {
        printf("The cache uses a no write-allocate and write-through policy.\n");
    }
    printf("Number of bits used for the index is %d.\n", c.dcache_index_bits);
    printf("Number of bits used for the offset is %d.\n\n", c.dcache_offset_bits);


    printf("L2-cache contains %d sets.\n", c.l2cache_num_sets);
    printf("Each set contains %d entries.\n", c.l2cache_set_size);
    printf("Each line is %d bytes.\n", c.l2cache_line_size);
    if (c.l2cache_wthrough == 'n') {
        printf("The cache uses a write-allocate and write-back policy.\n");
    }
    else {
        printf("The cache uses a no write-allocate and write-through policy.\n");
    }
    printf("Number of bits used for the index is %d.\n", c.l2cache_index_bits);
    printf("Number of bits used for the offset is %d.\n\n", c.l2cache_offset_bits);

    
    if (c.has_vaddr == 'y') {
        printf("The addresses read in are virtual addresses.\n");
        snprintf(buf, 20, "Virtual");
    }
    else {
        printf("The addresses read in are physical addresses.\n");
        if (c.has_tlb == 'y') {
            printf("hierarchy: TLB cannot be enabled when virtual addresses are disabled\n");
            return 0;
        }
        snprintf(buf, 20, "Physical");
    }

    if (c.has_tlb != 'y') printf("TLB is disabled in this configuration.\n");
    if (c.has_l2cache != 'y') printf("L2 cache is disabled in this configuration.\n");
    printf("\n");

    
    printf("%-8s %-6s %-4s %-6s %-3s %-4s %-4s %-4s %-6s %-3s %-4s %-6s %-3s %-s\n",
           buf, "Virt.", "Page", "TLB", "TLB", "TLB", "PT", "Phys", "",
           "DC", "DC", "", "L2", "L2"); 

    
    printf("%-8s %-6s %-4s %-6s %-3s %-4s %-4s %-4s %-6s %-3s %-4s %-6s %-3s %-4s\n",
           "Address", "Page #", "Off", "Tag", "Ind", "Res.", "Res.", "Pg #",
           "DC Tag", "Ind", "Res.", "L2 Tag", "Ind", "Res.");

    
    printf("-------- ------ ---- ------ --- ---- ---- ---- ------ --- ---- ------ --- ----\n");
    return 1;
}




int main(int argc, char** argv) {
    char access;
    char input[50];
    char tlb_res[10]= "", pt_res[10] = "", dc_res[10] = "", l2_res[10] = "";
    uint64_t address; 
    uint32_t phys_addr;
    int max_addr_len, vpn, page_offset, phys_page, result;
    int tlb_tag, tlb_idx;
    int dc_tag, dc_idx;
    int l2_tag, l2_idx;
    char checked_l2;
    char path[] = "./trace.config";

    
    addr cur;

    if (get_config(&c, path) < 0) {
        printf("bad config\n");
        return -1;
    }
    c.dcache_index_bits = num_bits(c.dcache_num_sets);
    c.dcache_offset_bits = num_bits(c.dcache_line_size);
    c.l2cache_index_bits = num_bits(c.l2cache_num_sets);
    c.l2cache_offset_bits = num_bits(c.l2cache_line_size);
    c.tlb_index_bits = num_bits(c.tlb_num_sets);
    c.pt_index_bits = num_bits(c.pt_vpages);
    c.pt_offset_bits = num_bits(c.pt_page_size);

    if (!print_config()) return -1;


    if (c.has_vaddr == 'y') {
        max_addr_len = 32;
    }
    else {
        max_addr_len = c.pt_offset_bits + num_bits(c.pt_ppages);
    }

    state_init();
    
    while (scanf("%c:%49s\n", &access, input) == 2) {
        phys_addr = 0;
        address = strtol(input, NULL, 16);
        checked_l2 = 'y';
        
        // printf("%s: %lu\n", input, address);
        // printf("%d vs %d\n", num_bits(address) + 1, max_addr_len);
        if ((num_bits(address) + 1) > max_addr_len) {
            printf("hierarchy: physical address %lx is too large\n", address);
            state_deinit();
            return -1;
        }

        // Get physical translation if needed
        page_offset = address & ((1 << c.pt_offset_bits) - 1);
        if (c.has_vaddr != 'y') {
            phys_page = address >> c.pt_offset_bits;
            phys_addr = address;
        }
        else {
            // tlb and pt stuff
            vpn = address >> c.pt_offset_bits;
            tlb_idx = vpn & ((1 << c.tlb_index_bits) - 1);
            tlb_tag = vpn >> c.tlb_index_bits;
            cur.page_num = vpn;
            cur.tag = tlb_tag;
            cur.index = tlb_idx;
            cur.offset = page_offset;


            if (c.has_tlb == 'y') {
                phys_page = check_tlb(cur);

                
                if (phys_page < 0) {
                    snprintf(tlb_res, 10, "miss");
                    result = check_pt(cur, &phys_page);

                    if (result < 0) {
                        snprintf(pt_res, 10, "miss");
                    }
                    else {
                        snprintf(pt_res, 10, "hit");
                    }
                }
                else {
                    snprintf(tlb_res, 10, "hit");
                    snprintf(pt_res, 10, " ");
                }
            }
            else {
                snprintf(tlb_res, 10, " ");
                result = check_pt(cur, &phys_page);

                if (result < 0) {
                    snprintf(pt_res, 10, "miss");     
                }
                else {
                    snprintf(pt_res, 10, "hit");
                }
            }


            phys_addr |= page_offset;
            phys_addr |= (phys_page << c.pt_offset_bits);
        }


        // Check DC and L2 (if needed)
        dc_idx = (phys_addr >> c.dcache_offset_bits) & ((1 << c.dcache_index_bits) - 1);
        dc_tag = (phys_addr >> (c.dcache_index_bits + c.dcache_offset_bits));
        cur.address = phys_addr;
        cur.index = dc_idx;
        cur.tag = dc_tag;
        switch (access) {
            case 'R':
                s.total_reads++;
                result = dc_read(cur);
                break;
            case 'W':
                s.total_writes++;
                result = dc_write(cur);
                break;
        }
        
        
        l2_idx = (phys_addr >> c.l2cache_offset_bits) & ((1 << c.l2cache_index_bits) - 1);
        l2_tag = (phys_addr >> (c.l2cache_index_bits + c.l2cache_offset_bits));
        cur.index = l2_idx;
        cur.tag = l2_tag;
        if (!result) {
            snprintf(dc_res, 10, "miss");
            checked_l2 = 'y';

            if (c.has_l2cache == 'y') {
                
                switch (access) {
                    case 'R':
                        result = l2_read(cur);
                        break;
                    case 'W':
                        if (c.dcache_wthrough == 'y') {
                            result = l2_write(cur); 
                        }
                        else {
                            result = l2_read(cur);
                        }
                        break;
                }
            

                if (result) snprintf(l2_res, 10, "hit");
                else snprintf(l2_res, 10, "miss");
            }
            else s.main_mem_refs++;
        }
        else {
            snprintf(dc_res, 10, "hit");

            if (c.dcache_wthrough == 'y' && access == 'W') {
                checked_l2 = 'y';
                snprintf(l2_res, 10, "hit");
            }
            else checked_l2 = 'n';
            
        }

        

        printf("%08x ", (uint32_t)address);
        if (c.has_vaddr == 'y') printf("%6x ", vpn);
        else printf("%6s ", "");
        printf("%4x ", page_offset);

        if (c.has_tlb == 'y') printf("%6x %3x %-4s ", tlb_tag, tlb_idx, tlb_res);
        else printf("%6s %3s %4s ", "", "", "");

        if (c.has_vaddr == 'y') printf("%-4s ", pt_res);
        else printf("%4s ", "");

        printf("%4x %6x %3x %-4s ", phys_page, dc_tag, dc_idx, dc_res);
        if (c.has_l2cache == 'y' && checked_l2 == 'y') printf("%6x %3x %-4s\n", l2_tag, l2_idx, l2_res);
        else printf("\n");
        // printf("%08x %6x %4x %6x %3x %4s %4s %4x %6x %3x %4s %6x %3x %4s", address, vpn, page_offset, );


    }

    printf("\n");
    // print simulation stats
    printf("Simulation statistics\n\n");

    printf("%-16s : %lu\n", "dtlb hits", s.tlb_hits);
    printf("%-16s : %lu\n", "dtlb misses", s.tlb_misses);
    if (c.has_tlb == 'y') printf("%-16s : %.6f\n\n", "dtlb hit ratio", (double)s.tlb_hits / (s.tlb_hits + s.tlb_misses));
    else printf("%-16s : %s\n\n", "dtlb hit ratio", "N/A");

    printf("%-16s : %lu\n", "pt hits", s.pt_hits);
    printf("%-16s : %lu\n", "pt faults", s.pt_faults);
    if (c.has_vaddr == 'y') printf("%-16s : %.6f\n\n", "pt hit ratio", (double)s.pt_hits / (s.pt_refs));
    else printf("%-16s : %s\n\n", "pt hit ratio", "N/A");

    printf("%-16s : %lu\n", "dc hits", s.dc_hits);
    printf("%-16s : %lu\n", "dc misses", s.dc_misses);
    printf("%-16s : %.6f\n\n", "dc hit ratio", (double)s.dc_hits / (s.dc_hits + s.dc_misses));

    printf("%-16s : %lu\n", "L2 hits", s.l2_hits);
    printf("%-16s : %lu\n", "L2 misses", s.l2_misses);
    if (c.has_l2cache == 'y') printf("%-16s : %.6f\n\n", "L2 hit ratio", (double)s.l2_hits / (s.l2_hits + s.l2_misses));
    else printf("%-16s : %s\n\n", "L2 hit ratio", "N/A");

    printf("%-16s : %lu\n", "Total reads", s.total_reads);
    printf("%-16s : %lu\n", "Total writes", s.total_writes);
    printf("%-16s : %.6f\n\n", "Ratio of reads", (double)s.total_reads / (s.total_reads + s.total_writes));

    printf("%-16s : %lu\n", "main memory refs", s.main_mem_refs);
    printf("%-16s : %lu\n", "page table refs", s.pt_refs);
    printf("%-16s : %lu\n", "disk refs", s.pt_faults);

    state_deinit();
    return 0;
}