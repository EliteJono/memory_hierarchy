#include "config.h"


int is_power2(int num) {
    if (num < 0) return 0;

    return num != 0 && ((num & (num-1)) == 0);
}


int num_bits(int64_t val) {
    int bits = 0;
    while (val > 0) {
        bits++;
        val >>= 1;  
    }

    bits--;
    return bits > 0 ? bits : 1; 
}




void config_init(config *c) {
    c->dcache_line_size = -1;
    c->dcache_num_sets = -1;
    c->dcache_set_size = -1;
    c->dcache_wthrough = -1;

    c->has_l2cache = -1;
    c->has_tlb = -1;
    c->has_vaddr = -1;

    c->tlb_num_sets = -1;
    c->tlb_set_size = -1;

    c->l2cache_line_size = -1;
    c->l2cache_num_sets = -1;
    c->l2cache_set_size = -1;
    c->l2cache_wthrough = -1;

    c->pt_page_size = -1;
    c->pt_ppages = -1;
    c->pt_vpages = -1;
}


int check_config(config *c) {
    if (c->dcache_line_size < 8 || !is_power2(c->dcache_line_size)) return 0;
    if (c->dcache_num_sets > 8192 || !is_power2(c->dcache_num_sets)) return 0;
    if (c->dcache_set_size > 8 || c->dcache_set_size < 0) return 0;
    if (c->dcache_wthrough == -1) return 0;

    if (c->tlb_num_sets > 256 || !is_power2(c->tlb_num_sets)) return 0;
    if (c->tlb_set_size > 8 || c->tlb_set_size < 0) return 0;
    
    if (c->l2cache_line_size < c->dcache_line_size || !is_power2(c->l2cache_line_size)) return 0;
    if (!is_power2(c->l2cache_num_sets)) return 0;
    if (c->l2cache_set_size > 8 || c->l2cache_set_size < 0) return 0;
    if (c->l2cache_wthrough == -1) return 0;

    if (c->pt_vpages > 8192 || !is_power2(c->pt_vpages)) return 0;
    if (c->pt_ppages > 1024 || !is_power2(c->pt_ppages)) return 0;
    if (c->pt_page_size == -1) return 0;

    if (c->has_l2cache == -1) return 0;
    if (c->has_tlb == -1) return 0;
    if (c->has_vaddr == -1) return 0;

    return 1;
}





int get_config(config* c, const char* path) {
    char buf[512];
    int section = 0;
    FILE *f = fopen(path, "r");
    if (!f) {
        printf("bad config path\n");
        return -1;
    }
    

    while (fgets(buf, 512, f) != NULL) {
        char val = '.';
        int32_t num = 0;
        

        if (strcmp(buf, "Data TLB configuration\n") == 0)         section = TLB;
        else if (strcmp(buf, "Data Cache configuration\n") == 0)  section = DCACHE;
        else if (strcmp(buf, "L2 Cache configuration\n") == 0)    section = L2CACHE;

        else if (sscanf(buf, "Number of sets: %d\n", &num) == 1) {
            if (section == TLB) c->tlb_num_sets = num;
            else if (section == DCACHE) c->dcache_num_sets = num;
            else if (section == L2CACHE) c->l2cache_num_sets = num;
        }

        else if (sscanf(buf, "Set size: %d\n", &num) == 1) {
            if (section == TLB) c->tlb_set_size = num;
            else if (section == DCACHE) c->dcache_set_size = num;
            else if (section == L2CACHE) c->l2cache_set_size = num;
        }

        else if (sscanf(buf, "Line size: %d\n", &num) == 1) {
            if (section == DCACHE) c->dcache_line_size = num;
            else if (section == L2CACHE) c->l2cache_line_size = num;
        }
        else if (sscanf(buf, "Number of virtual pages: %d\n", &num) == 1) {
            c->pt_vpages = num;
        }
        else if (sscanf(buf, "Number of physical pages: %d\n", &num) == 1) {
            c->pt_ppages = num;
        }
        else if (sscanf(buf, "Page size: %d\n", &num) == 1) {
            c->pt_page_size = num;
        }
        else if (sscanf(buf, "Write through/no write allocate: %c\n", &val) == 1) {
            if (val != 'y' && val != 'n') {
                printf("bad write through\n");
                fclose(f);
                return -1;
            }

            if (section == DCACHE) c->dcache_wthrough = val;
            else if (section == L2CACHE) c->l2cache_wthrough = val;
        }
        else if (sscanf(buf, "Virtual addresses: %c\n", &val) == 1) {
            if (val != 'y' && val != 'n') {
                printf("bad VA\n");
                fclose(f);
                return -1;
            }
            c->has_vaddr = val;
        }
        else if (sscanf(buf, "TLB: %c\n", &val) == 1) {
            if (val != 'y' && val != 'n') {
                printf("bad tlb\n");
                fclose(f);
                return -1;
            }
            c->has_tlb = val;
        }
        else if (sscanf(buf, "L2 cache: %c\n", &val) == 1) {
            if (val != 'y' && val != 'n') {
                printf("bad l2 cache\n");
                fclose(f);
                return -1;
            }
            c->has_l2cache = val;
        }
    }


    fclose(f);
    return check_config(c) - 1;
}

