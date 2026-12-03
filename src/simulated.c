#include "cache_project.h"

void process_grid_optimized_simulated(Tile *grid,
                                      int rows,
                                      int columns,
                                      Cache *cache) {
    /* TODO */
    (void)grid;
    (void)rows;
    (void)columns;
    (void)cache;
}

CacheChoice choose_cache_configuration(void) {
    CacheChoice choice;

    /* TODO: choose one supported replacement, write, and allocation policy. */
    choice.replacement_policy = REPLACEMENT_FIFO;
    choice.write_policy = WRITE_THROUGH;
    choice.allocation_policy = WRITE_ALLOCATE;
    return choice;
}
