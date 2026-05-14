#pragma once

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>


#define TLB 0
#define DCACHE 1
#define L2CACHE 2


typedef struct config {
    int32_t tlb_num_sets, tlb_set_size, tlb_index_bits;

    int32_t pt_vpages, pt_ppages, pt_page_size, pt_index_bits, pt_offset_bits;

    int32_t dcache_num_sets, dcache_set_size, dcache_line_size, dcache_index_bits, dcache_offset_bits;
    int8_t dcache_wthrough;

    int32_t l2cache_num_sets, l2cache_set_size, l2cache_line_size, l2cache_index_bits, l2cache_offset_bits;
    int8_t l2cache_wthrough;

    int8_t has_vaddr, has_tlb, has_l2cache; 
} config;


int get_config(config *, const char*);

void config_init(config *);

int check_config(config *);

int is_power2(int);

int num_bits(int64_t);