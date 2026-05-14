#pragma once
#include "config.h"

typedef struct line {
    int tag;
    int valid;
    union {
        int page_number; // for TLB
        int dirty; // for write back cache
    };
} line;

typedef struct set {
    int cur_size;
    int *lru;
    line *ways;
} set;

typedef struct entry {
    int valid;      
    int ppn; 
    // int offset;       
} entry;


typedef struct addr {
    uint64_t page_num, address;
    int tag, index;
    int offset;
} addr;

// to keep track of which blocks I've seen for a PPN
typedef struct pt_inputs {
    uint64_t *blocks;
    int size;
} pt_inputs;

typedef struct {
    set *tlb_sets; 

    entry *pt;      
    int *ppn_to_vpn;     
    int next_free_page; 
    int *pt_lru; 
    pt_inputs *seen_blocks;

    set *dcache_sets;
    set *l2_sets;

    
    uint64_t tlb_hits, tlb_misses;
    uint64_t pt_hits, pt_faults;
    uint64_t dc_hits, dc_misses;
    uint64_t l2_hits, l2_misses;
    uint64_t total_reads, total_writes;
    uint64_t main_mem_refs; 
    uint64_t pt_refs;  
    // uint64_t disk_refs;        
} state;


void update_lru(int*, int, int);

int check_tlb(addr);
int check_pt(addr, int*);
void update_tlb(addr, int);
int request_page(addr);
void add_block(addr, int);

int dc_read(addr);
int dc_write(addr);
int l2_read(addr);
int l2_write(addr);
void update_dc(addr, int);
void update_l2(addr, int);
void invalidate_cache(uint32_t, int);


