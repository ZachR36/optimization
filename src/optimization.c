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
   __m128i vals = _mm_loadu_si128((const __m128i *) values);
   __m128i dels = _mm_loadu_si128((const __m128i *) deltas);
   __m128i result = _mm_add_epi16(vals, dels);
   _mm_storeu_si128((__m128i *) values, result);

   for(int i = 8; i < TILE_LANES; i++){
        values[i] = values[i] + deltas[i];
   }
}

long process_grid_optimized(Tile grid[][GRID_COLS], int rows) {
    long total = 0;
    for(int row = 0; row < rows; row++){
        for(int col = 0; col < GRID_COLS; col++){
            Tile *tile = &grid[row][col];
            add_values_simd(tile->values,tile->deltas);
            int sum = sum_values_unrolled(tile->values);
            total += tile->checksum = sum;
            tile->dirty = 1;
        }
    }
    return total;
}
