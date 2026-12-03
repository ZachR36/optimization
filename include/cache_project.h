#ifndef CACHE_PROJECT_H
#define CACHE_PROJECT_H

#include <emmintrin.h>

#define TILE_LANES 12
#define GRID_COLS 64
#define MAX_CACHE_LINES 16
#define CACHE_LINE_BYTES 64

#define REPLACEMENT_FIFO 0
#define REPLACEMENT_LRU 1
#define REPLACEMENT_RANDOM 2

#define WRITE_THROUGH 0
#define WRITE_BACK 1

#define WRITE_ALLOCATE 0
#define NO_WRITE_ALLOCATE 1

typedef struct {
    char type;
    short values[TILE_LANES];
    short deltas[TILE_LANES];
    int checksum;
    char dirty;
} Tile;

typedef struct {
    int valid;
    int line_number;
    int dirty;
    int inserted_at;
    int last_used_at;
} CacheLine;

typedef struct {
    CacheLine lines[MAX_CACHE_LINES];
    int capacity;
    int replacement_policy;
    int write_policy;
    int allocation_policy;
    int clock;
    unsigned int random_state;

    long hits;
    long misses;
    long evictions;
    long write_backs;
    long lower_level_writes;
} Cache;

typedef struct {
    int replacement_policy;
    int write_policy;
    int allocation_policy;
} CacheChoice;

/* Module 1: layout and address calculations */
int tile_size_bytes(void);
int tile_type_offset(void);
int tile_values_offset(void);
int tile_deltas_offset(void);
int tile_checksum_offset(void);
int tile_dirty_offset(void);
long tile_byte_offset(int row, int column, int columns);
long value_byte_offset(int row, int column, int lane, int columns);
long delta_byte_offset(int row, int column, int lane, int columns);
long checksum_byte_offset(int row, int column, int columns);
long dirty_byte_offset(int row, int column, int columns);

/* Module 2-4: cache simulator */
void cache_init(Cache *cache,
                int capacity,
                int replacement_policy,
                int write_policy,
                int allocation_policy);
int cache_find_line(const Cache *cache, int line_number);
int choose_fifo(const Cache *cache);
int choose_lru(const Cache *cache);
int choose_random(Cache *cache);
void cache_access(Cache *cache, int byte_address, int is_write);
void cache_flush(Cache *cache);

/* Supplied helpers. Do not modify or reimplement these. */
int supplied_random_slot(Cache *cache);
long cache_total_cost(const Cache *cache);

/* Module 5-6: simulated workload */
void process_grid_naive_simulated(Tile *grid,
                                  int rows,
                                  int columns,
                                  Cache *cache);
void process_grid_optimized_simulated(Tile *grid,
                                      int rows,
                                      int columns,
                                      Cache *cache);
CacheChoice choose_cache_configuration(void);

/* Module 7-10: real C optimization */
long process_grid_naive(Tile grid[][GRID_COLS], int rows);
long process_grid_locality(Tile grid[][GRID_COLS], int rows);
int sum_values_unrolled(const short values[TILE_LANES]);
void add_values_simd(short values[TILE_LANES],
                     const short deltas[TILE_LANES]);
long process_grid_optimized(Tile grid[][GRID_COLS], int rows);

#endif
