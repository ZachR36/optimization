#include "cache_project.h"

void cache_init(Cache *cache,
                int capacity,
                int replacement_policy,
                int write_policy,
                int allocation_policy) {
    /* TODO */
    (void)cache;
    (void)capacity;
    (void)replacement_policy;
    (void)write_policy;
    (void)allocation_policy;
}

int cache_find_line(const Cache *cache, int line_number) {
    /* TODO */
    (void)cache;
    (void)line_number;
    return -1;
}

int choose_fifo(const Cache *cache) {
    /* TODO */
    (void)cache;
    return -1;
}

int choose_lru(const Cache *cache) {
    /* TODO */
    (void)cache;
    return -1;
}

int choose_random(Cache *cache) {
    /* TODO */
    (void)cache;
    return -1;
}

void cache_access(Cache *cache, int byte_address, int is_write) {
    /* TODO */
    (void)cache;
    (void)byte_address;
    (void)is_write;
}

void cache_flush(Cache *cache) {
    /* TODO */
    (void)cache;
}
