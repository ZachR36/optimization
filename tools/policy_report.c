#include "cache_project.h"

#include <stdio.h>
#include <stdlib.h>

static const char *replacement_name(int policy) {
    if (policy == REPLACEMENT_FIFO) {
        return "FIFO";
    }
    if (policy == REPLACEMENT_LRU) {
        return "LRU";
    }
    return "Random";
}

static const char *write_name(int policy) {
    return policy == WRITE_THROUGH ? "write-through" : "write-back";
}

static const char *allocation_name(int policy) {
    return policy == WRITE_ALLOCATE ? "write-allocate" : "no-write-allocate";
}

static void fill_grid(Tile *grid, int rows, int columns) {
    int row;
    int column;
    int lane;

    for (row = 0; row < rows; row++) {
        for (column = 0; column < columns; column++) {
            Tile *tile = &grid[row * columns + column];
            tile->type = (char)((row + column) % 4);
            tile->checksum = 0;
            tile->dirty = 0;

            for (lane = 0; lane < TILE_LANES; lane++) {
                tile->values[lane] =
                    (short)(row * 7 + column * 3 + lane - 20);
                tile->deltas[lane] = (short)((lane % 5) - 2);
            }
        }
    }
}

int main(void) {
    const int rows = 24;
    const int columns = 24;
    const int count = rows * columns;
    int replacement;
    int write_policy;
    int allocation_policy;

    printf("replacement,write policy,store-miss policy,hits,misses,evictions,"
           "write backs,lower writes,total cost\n");

    for (replacement = REPLACEMENT_FIFO;
         replacement <= REPLACEMENT_RANDOM;
         replacement++) {
        for (write_policy = WRITE_THROUGH;
             write_policy <= WRITE_BACK;
             write_policy++) {
            for (allocation_policy = WRITE_ALLOCATE;
                 allocation_policy <= NO_WRITE_ALLOCATE;
                 allocation_policy++) {
                Tile *grid = malloc((size_t)count * sizeof(Tile));
                Cache cache;

                if (grid == NULL) {
                    fprintf(stderr, "allocation failed\n");
                    return 1;
                }

                fill_grid(grid, rows, columns);
                cache_init(&cache, 8, replacement,
                           write_policy, allocation_policy);
                process_grid_optimized_simulated(grid, rows, columns, &cache);
                cache_flush(&cache);

                printf("%s,%s,%s,%ld,%ld,%ld,%ld,%ld,%ld\n",
                       replacement_name(replacement),
                       write_name(write_policy),
                       allocation_name(allocation_policy),
                       cache.hits,
                       cache.misses,
                       cache.evictions,
                       cache.write_backs,
                       cache.lower_level_writes,
                       cache_total_cost(&cache));

                free(grid);
            }
        }
    }

    return 0;
}
