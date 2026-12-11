#include "cache_project.h"

long process_grid_locality(Tile grid[][GRID_COLS], int rows) {
    long total = 0;
    for(int row = 0; row < rows; row++){
        for(int col = 0; col < GRID_COLS; col++){
            Tile *tile = &grid[row][col];
            int sum = 0;
            for (int lane = 0; lane < TILE_LANES; lane++) {
                tile->values[lane] = tile->values[lane] + tile->deltas[lane];
                sum += (int) tile->values[lane];
            }
            total += tile->checksum = sum;
            tile->dirty = 1;
        }
    }
    return total;
}

int sum_values_unrolled(const short values[TILE_LANES]) {
    /* TODO */
    int sum = 0;
    for (int i = 0; i < TILE_LANES; i += 4){
        sum += (int) values[i];
        sum += (int) values[i+1];
        sum += (int) values[i+2];
        sum += (int) values[i+3];
    }
    return sum;
}

void add_values_simd(short values[TILE_LANES],
                     const short deltas[TILE_LANES]) {
    /* TODO */
    (void)values;
    (void)deltas;
}

long process_grid_optimized(Tile grid[][GRID_COLS], int rows) {
    /* TODO */
    (void)grid;
    (void)rows;
    return 0;
}
