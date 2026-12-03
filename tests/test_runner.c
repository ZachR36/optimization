#include "cache_project.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static void fill_flat_grid(Tile *grid, int rows, int columns) {
    int row;
    int column;
    int lane;

    for (row = 0; row < rows; row++) {
        for (column = 0; column < columns; column++) {
            Tile *tile = &grid[row * columns + column];
            tile->type = (char)((row + column) % 4);
            tile->checksum = -1;
            tile->dirty = 0;

            for (lane = 0; lane < TILE_LANES; lane++) {
                tile->values[lane] =
                    (short)(row * 7 + column * 3 + lane - 20);
                tile->deltas[lane] =
                    (short)((lane % 5) - 2);
            }
        }
    }
}

static void fill_fixed_grid(Tile grid[][GRID_COLS], int rows) {
    fill_flat_grid(&grid[0][0], rows, GRID_COLS);
}

static int same_tiles(const Tile *a, const Tile *b, int count) {
    int i;
    int lane;

    for (i = 0; i < count; i++) {
        if (a[i].type != b[i].type ||
            a[i].checksum != b[i].checksum ||
            a[i].dirty != b[i].dirty) {
            return 0;
        }

        for (lane = 0; lane < TILE_LANES; lane++) {
            if (a[i].values[lane] != b[i].values[lane] ||
                a[i].deltas[lane] != b[i].deltas[lane]) {
                return 0;
            }
        }
    }

    return 1;
}

static int test_layout(void) {
    Tile tile;
    long type_offset = (char *)&tile.type - (char *)&tile;
    long values_offset = (char *)&tile.values[0] - (char *)&tile;
    long deltas_offset = (char *)&tile.deltas[0] - (char *)&tile;
    long checksum_offset = (char *)&tile.checksum - (char *)&tile;
    long dirty_offset = (char *)&tile.dirty - (char *)&tile;

    CHECK(tile_size_bytes() == (int)sizeof(Tile));
    CHECK(tile_type_offset() == type_offset);
    CHECK(tile_values_offset() == values_offset);
    CHECK(tile_deltas_offset() == deltas_offset);
    CHECK(tile_checksum_offset() == checksum_offset);
    CHECK(tile_dirty_offset() == dirty_offset);

    CHECK(tile_byte_offset(1, 2, 5) ==
          (long)(1 * 5 + 2) * (long)sizeof(Tile));
    CHECK(value_byte_offset(1, 2, 3, 5) ==
          tile_byte_offset(1, 2, 5) + values_offset +
          3L * (long)sizeof(short));
    CHECK(delta_byte_offset(1, 2, 3, 5) ==
          tile_byte_offset(1, 2, 5) + deltas_offset +
          3L * (long)sizeof(short));
    CHECK(checksum_byte_offset(1, 2, 5) ==
          tile_byte_offset(1, 2, 5) + checksum_offset);
    CHECK(dirty_byte_offset(1, 2, 5) ==
          tile_byte_offset(1, 2, 5) + dirty_offset);

    CHECK(value_byte_offset(0, 1, 0, 5) / CACHE_LINE_BYTES == 0);
    CHECK(delta_byte_offset(0, 1, 0, 5) / CACHE_LINE_BYTES == 1);

    return 0;
}

static int test_cache_core(void) {
    Cache cache;

    cache_init(&cache, 3, REPLACEMENT_FIFO, WRITE_THROUGH, WRITE_ALLOCATE);
    CHECK(cache.capacity == 3);
    CHECK(cache.hits == 0 && cache.misses == 0);
    CHECK(cache_find_line(&cache, 0) == -1);

    cache_access(&cache, 0, 0);
    CHECK(cache.misses == 1 && cache.hits == 0);
    CHECK(cache_find_line(&cache, 0) >= 0);

    cache_access(&cache, 4, 0);
    CHECK(cache.misses == 1 && cache.hits == 1);

    cache_access(&cache, 64, 0);
    CHECK(cache.misses == 2 && cache.hits == 1);
    CHECK(cache_find_line(&cache, 1) >= 0);

    return 0;
}

static int test_replacement(void) {
    Cache fifo;
    Cache lru;
    Cache random_cache;
    int i;

    cache_init(&fifo, 3, REPLACEMENT_FIFO, WRITE_THROUGH, WRITE_ALLOCATE);
    cache_access(&fifo, 0 * CACHE_LINE_BYTES, 0);
    cache_access(&fifo, 1 * CACHE_LINE_BYTES, 0);
    cache_access(&fifo, 2 * CACHE_LINE_BYTES, 0);
    cache_access(&fifo, 0 * CACHE_LINE_BYTES, 0);
    cache_access(&fifo, 3 * CACHE_LINE_BYTES, 0);
    CHECK(cache_find_line(&fifo, 0) == -1);
    CHECK(cache_find_line(&fifo, 1) >= 0);
    CHECK(fifo.evictions == 1);

    cache_init(&lru, 3, REPLACEMENT_LRU, WRITE_THROUGH, WRITE_ALLOCATE);
    cache_access(&lru, 0 * CACHE_LINE_BYTES, 0);
    cache_access(&lru, 1 * CACHE_LINE_BYTES, 0);
    cache_access(&lru, 2 * CACHE_LINE_BYTES, 0);
    cache_access(&lru, 0 * CACHE_LINE_BYTES, 0);
    cache_access(&lru, 3 * CACHE_LINE_BYTES, 0);
    CHECK(cache_find_line(&lru, 0) >= 0);
    CHECK(cache_find_line(&lru, 1) == -1);
    CHECK(lru.evictions == 1);

    cache_init(&random_cache, 3, REPLACEMENT_RANDOM,
               WRITE_THROUGH, WRITE_ALLOCATE);
    for (i = 0; i < 20; i++) {
        int slot = choose_random(&random_cache);
        CHECK(slot >= 0 && slot < 3);
    }

    return 0;
}

static int test_write_policies(void) {
    Cache cache;
    int slot;

    cache_init(&cache, 2, REPLACEMENT_FIFO,
               WRITE_THROUGH, WRITE_ALLOCATE);
    cache_access(&cache, 0, 1);
    CHECK(cache.misses == 1);
    CHECK(cache.lower_level_writes == 1);
    slot = cache_find_line(&cache, 0);
    CHECK(slot >= 0 && cache.lines[slot].dirty == 0);
    cache_access(&cache, 4, 1);
    CHECK(cache.hits == 1);
    CHECK(cache.lower_level_writes == 2);

    cache_init(&cache, 2, REPLACEMENT_FIFO,
               WRITE_BACK, WRITE_ALLOCATE);
    cache_access(&cache, 0, 1);
    slot = cache_find_line(&cache, 0);
    CHECK(slot >= 0 && cache.lines[slot].dirty == 1);
    CHECK(cache.lower_level_writes == 0);
    cache_access(&cache, 4, 1);
    CHECK(cache.hits == 1 && cache.lower_level_writes == 0);

    cache_init(&cache, 2, REPLACEMENT_FIFO,
               WRITE_BACK, NO_WRITE_ALLOCATE);
    cache_access(&cache, 0, 1);
    CHECK(cache.misses == 1);
    CHECK(cache_find_line(&cache, 0) == -1);
    CHECK(cache.lower_level_writes == 1);
    cache_access(&cache, 0, 1);
    CHECK(cache.misses == 2);
    CHECK(cache.lower_level_writes == 2);

    cache_init(&cache, 1, REPLACEMENT_FIFO,
               WRITE_BACK, WRITE_ALLOCATE);
    cache_access(&cache, 0, 1);
    cache_access(&cache, CACHE_LINE_BYTES, 0);
    CHECK(cache.evictions == 1);
    CHECK(cache.write_backs == 1);
    CHECK(cache.lower_level_writes == 1);

    return 0;
}

static int test_flush(void) {
    Cache cache;
    int slot0;
    int slot1;

    cache_init(&cache, 2, REPLACEMENT_LRU,
               WRITE_BACK, WRITE_ALLOCATE);
    cache_access(&cache, 0, 1);
    cache_access(&cache, CACHE_LINE_BYTES, 1);
    CHECK(cache.lower_level_writes == 0);

    cache_flush(&cache);
    CHECK(cache.write_backs == 2);
    CHECK(cache.lower_level_writes == 2);

    slot0 = cache_find_line(&cache, 0);
    slot1 = cache_find_line(&cache, 1);
    CHECK(slot0 >= 0 && cache.lines[slot0].dirty == 0);
    CHECK(slot1 >= 0 && cache.lines[slot1].dirty == 0);

    cache_flush(&cache);
    CHECK(cache.write_backs == 2);
    CHECK(cache.lower_level_writes == 2);

    return 0;
}

static int test_simulated_correctness(void) {
    const int rows = 5;
    const int columns = 7;
    const int count = rows * columns;
    Tile *naive = malloc((size_t)count * sizeof(Tile));
    Tile *optimized = malloc((size_t)count * sizeof(Tile));
    Cache naive_cache;
    Cache optimized_cache;

    CHECK(naive != NULL && optimized != NULL);
    fill_flat_grid(naive, rows, columns);
    memcpy(optimized, naive, (size_t)count * sizeof(Tile));

    cache_init(&naive_cache, 8, REPLACEMENT_LRU,
               WRITE_BACK, WRITE_ALLOCATE);
    cache_init(&optimized_cache, 8, REPLACEMENT_LRU,
               WRITE_BACK, WRITE_ALLOCATE);

    process_grid_naive_simulated(naive, rows, columns, &naive_cache);
    process_grid_optimized_simulated(optimized, rows, columns, &optimized_cache);

    CHECK(naive_cache.hits + naive_cache.misses ==
          (long)count * (TILE_LANES * 4 + 2));
    CHECK(optimized_cache.hits + optimized_cache.misses ==
          (long)count * (TILE_LANES * 3 + 2));
    CHECK(same_tiles(naive, optimized, count));

    free(naive);
    free(optimized);
    return 0;
}

static long run_simulated_cost(int replacement,
                               int write_policy,
                               int allocation_policy,
                               int optimized_version) {
    const int rows = 24;
    const int columns = 24;
    const int count = rows * columns;
    Tile *grid = malloc((size_t)count * sizeof(Tile));
    Cache cache;
    long cost;

    if (grid == NULL) {
        return -1;
    }

    fill_flat_grid(grid, rows, columns);
    cache_init(&cache, 8, replacement, write_policy, allocation_policy);

    if (optimized_version) {
        process_grid_optimized_simulated(grid, rows, columns, &cache);
    } else {
        process_grid_naive_simulated(grid, rows, columns, &cache);
    }

    if (optimized_version) {
        if (cache.hits + cache.misses !=
            (long)count * (TILE_LANES * 3 + 2)) {
            free(grid);
            return -1;
        }
    } else {
        if (cache.hits + cache.misses !=
            (long)count * (TILE_LANES * 4 + 2)) {
            free(grid);
            return -1;
        }
    }

    cache_flush(&cache);
    cost = cache_total_cost(&cache);
    free(grid);
    return cost;
}

static int valid_choice(CacheChoice choice) {
    return choice.replacement_policy >= REPLACEMENT_FIFO &&
           choice.replacement_policy <= REPLACEMENT_RANDOM &&
           choice.write_policy >= WRITE_THROUGH &&
           choice.write_policy <= WRITE_BACK &&
           choice.allocation_policy >= WRITE_ALLOCATE &&
           choice.allocation_policy <= NO_WRITE_ALLOCATE;
}

static int test_simulated_performance(void) {
    CacheChoice choice = choose_cache_configuration();
    long naive_cost;
    long selected_cost;
    long best_cost = -1;
    int replacement;
    int write_policy;
    int allocation_policy;

    CHECK(valid_choice(choice));

    naive_cost = run_simulated_cost(REPLACEMENT_LRU,
                                    WRITE_BACK,
                                    WRITE_ALLOCATE,
                                    0);
    selected_cost = run_simulated_cost(choice.replacement_policy,
                                       choice.write_policy,
                                       choice.allocation_policy,
                                       1);
    CHECK(naive_cost > 0 && selected_cost > 0);
    CHECK(selected_cost * 100 <= naive_cost * 60);

    for (replacement = REPLACEMENT_FIFO;
         replacement <= REPLACEMENT_RANDOM;
         replacement++) {
        for (write_policy = WRITE_THROUGH;
             write_policy <= WRITE_BACK;
             write_policy++) {
            for (allocation_policy = WRITE_ALLOCATE;
                 allocation_policy <= NO_WRITE_ALLOCATE;
                 allocation_policy++) {
                long cost = run_simulated_cost(replacement,
                                               write_policy,
                                               allocation_policy,
                                               1);
                if (best_cost < 0 || cost < best_cost) {
                    best_cost = cost;
                }
            }
        }
    }

    CHECK(selected_cost * 100 <= best_cost * 105);
    return 0;
}

static int test_locality(void) {
    const int rows = 4;
    Tile (*naive)[GRID_COLS] =
        malloc((size_t)rows * sizeof(*naive));
    Tile (*locality)[GRID_COLS] =
        malloc((size_t)rows * sizeof(*locality));
    long expected;
    long actual;

    CHECK(naive != NULL && locality != NULL);
    fill_fixed_grid(naive, rows);
    memcpy(locality, naive, (size_t)rows * sizeof(*naive));

    expected = process_grid_naive(naive, rows);
    actual = process_grid_locality(locality, rows);

    CHECK(actual == expected);
    CHECK(same_tiles(&naive[0][0], &locality[0][0], rows * GRID_COLS));

    free(naive);
    free(locality);
    return 0;
}

static int test_unrolling(void) {
    short values[TILE_LANES] = {
        5, -2, 7, 10,
        -4, 3, 1, 8,
        6, -9, 2, 4
    };

    CHECK(sum_values_unrolled(values) == 31);
    return 0;
}

static int test_simd(void) {
    short values[TILE_LANES] = {
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12
    };
    short deltas[TILE_LANES] = {
        10, -1, 20, -2, 30, -3, 40, -4, 50, -5, 60, -6
    };
    short expected[TILE_LANES] = {
        11, 1, 23, 2, 35, 3, 47, 4, 59, 5, 71, 6
    };
    int i;

    add_values_simd(values, deltas);
    for (i = 0; i < TILE_LANES; i++) {
        CHECK(values[i] == expected[i]);
    }

    return 0;
}

static int test_final(void) {
    const int rows = 4;
    Tile (*naive)[GRID_COLS] =
        malloc((size_t)rows * sizeof(*naive));
    Tile (*optimized)[GRID_COLS] =
        malloc((size_t)rows * sizeof(*optimized));
    long expected;
    long actual;

    CHECK(naive != NULL && optimized != NULL);
    fill_fixed_grid(naive, rows);
    memcpy(optimized, naive, (size_t)rows * sizeof(*naive));

    expected = process_grid_naive(naive, rows);
    actual = process_grid_optimized(optimized, rows);

    CHECK(actual == expected);
    CHECK(same_tiles(&naive[0][0], &optimized[0][0], rows * GRID_COLS));

    free(naive);
    free(optimized);
    return 0;
}

int main(int argc, char **argv) {
    int result;

    if (argc != 2) {
        fprintf(stderr, "usage: %s TEST_NAME\n", argv[0]);
        return 2;
    }

    if (strcmp(argv[1], "layout") == 0) {
        result = test_layout();
    } else if (strcmp(argv[1], "cache-core") == 0) {
        result = test_cache_core();
    } else if (strcmp(argv[1], "replacement") == 0) {
        result = test_replacement();
    } else if (strcmp(argv[1], "write-policies") == 0) {
        result = test_write_policies();
    } else if (strcmp(argv[1], "flush") == 0) {
        result = test_flush();
    } else if (strcmp(argv[1], "simulated-correctness") == 0) {
        result = test_simulated_correctness();
    } else if (strcmp(argv[1], "simulated-performance") == 0) {
        result = test_simulated_performance();
    } else if (strcmp(argv[1], "locality") == 0) {
        result = test_locality();
    } else if (strcmp(argv[1], "unrolling") == 0) {
        result = test_unrolling();
    } else if (strcmp(argv[1], "simd") == 0) {
        result = test_simd();
    } else if (strcmp(argv[1], "final") == 0) {
        result = test_final();
    } else {
        fprintf(stderr, "unknown test: %s\n", argv[1]);
        return 2;
    }

    if (result == 0) {
        printf("PASS: %s\n", argv[1]);
    }
    return result;
}
