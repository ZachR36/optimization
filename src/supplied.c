#include "cache_project.h"

int supplied_random_slot(Cache *cache) {
    cache->random_state = cache->random_state * 1103515245u + 12345u;
    return (int)((cache->random_state >> 16) % (unsigned int)cache->capacity);
}

long cache_total_cost(const Cache *cache) {
    long accesses = cache->hits + cache->misses;
    return accesses + cache->misses * 50 + cache->lower_level_writes * 50;
}

void process_grid_naive_simulated(Tile *grid,
                                  int rows,
                                  int columns,
                                  Cache *cache) {
    int column;
    int row;
    int lane;

    /* Pass 1: update every value. This intentionally walks by columns. */
    for (column = 0; column < columns; column++) {
        for (row = 0; row < rows; row++) {
            Tile *tile = &grid[row * columns + column];

            for (lane = 0; lane < TILE_LANES; lane++) {
                short value;
                short delta;
                long value_address = value_byte_offset(row, column, lane, columns);
                long delta_address = delta_byte_offset(row, column, lane, columns);

                cache_access(cache, (int)value_address, 0);
                value = tile->values[lane];

                cache_access(cache, (int)delta_address, 0);
                delta = tile->deltas[lane];

                cache_access(cache, (int)value_address, 1);
                tile->values[lane] = (short)(value + delta);
            }
        }
    }

    /* Pass 2: read the updated values and write each checksum. */
    for (column = 0; column < columns; column++) {
        for (row = 0; row < rows; row++) {
            Tile *tile = &grid[row * columns + column];
            int sum = 0;

            for (lane = 0; lane < TILE_LANES; lane++) {
                long address = value_byte_offset(row, column, lane, columns);
                cache_access(cache, (int)address, 0);
                sum += tile->values[lane];
            }

            cache_access(cache,
                         (int)checksum_byte_offset(row, column, columns),
                         1);
            tile->checksum = sum;
        }
    }

    /* Pass 3: mark every tile dirty. */
    for (column = 0; column < columns; column++) {
        for (row = 0; row < rows; row++) {
            Tile *tile = &grid[row * columns + column];
            cache_access(cache,
                         (int)dirty_byte_offset(row, column, columns),
                         1);
            tile->dirty = 1;
        }
    }
}

long process_grid_naive(Tile grid[][GRID_COLS], int rows) {
    int column;
    int row;
    int lane;
    long total = 0;

    /* Pass 1: update values. */
    for (column = 0; column < GRID_COLS; column++) {
        for (row = 0; row < rows; row++) {
            for (lane = 0; lane < TILE_LANES; lane++) {
                grid[row][column].values[lane] =
                    (short)(grid[row][column].values[lane] +
                            grid[row][column].deltas[lane]);
            }
        }
    }

    /* Pass 2: calculate checksums. */
    for (column = 0; column < GRID_COLS; column++) {
        for (row = 0; row < rows; row++) {
            int sum = 0;
            for (lane = 0; lane < TILE_LANES; lane++) {
                sum += grid[row][column].values[lane];
            }
            grid[row][column].checksum = sum;
            total += sum;
        }
    }

    /* Pass 3: mark tiles dirty. */
    for (column = 0; column < GRID_COLS; column++) {
        for (row = 0; row < rows; row++) {
            grid[row][column].dirty = 1;
        }
    }

    return total;
}
