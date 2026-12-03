#define _POSIX_C_SOURCE 200809L

#include "cache_project.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define BENCHMARK_ROWS 8192
#define RUNS 5

static volatile long benchmark_sink;

static void fill_grid(Tile grid[][GRID_COLS], int rows) {
    int row;
    int column;
    int lane;

    for (row = 0; row < rows; row++) {
        for (column = 0; column < GRID_COLS; column++) {
            grid[row][column].type = (char)((row + column) % 4);
            grid[row][column].checksum = 0;
            grid[row][column].dirty = 0;

            for (lane = 0; lane < TILE_LANES; lane++) {
                grid[row][column].values[lane] =
                    (short)((row + column + lane) % 101 - 50);
                grid[row][column].deltas[lane] =
                    (short)((lane % 5) - 2);
            }
        }
    }
}

static double elapsed_seconds(struct timespec start, struct timespec end) {
    double seconds = (double)(end.tv_sec - start.tv_sec);
    double nanoseconds = (double)(end.tv_nsec - start.tv_nsec) / 1000000000.0;
    return seconds + nanoseconds;
}

static void sort_times(double times[RUNS]) {
    int i;
    int j;

    for (i = 0; i < RUNS; i++) {
        for (j = i + 1; j < RUNS; j++) {
            if (times[j] < times[i]) {
                double temporary = times[i];
                times[i] = times[j];
                times[j] = temporary;
            }
        }
    }
}

static double benchmark_naive(Tile original[][GRID_COLS],
                              Tile work[][GRID_COLS]) {
    double times[RUNS];
    int run;

    for (run = 0; run < RUNS; run++) {
        struct timespec start;
        struct timespec end;

        memcpy(work, original,
               (size_t)BENCHMARK_ROWS * sizeof(*work));
        clock_gettime(CLOCK_MONOTONIC, &start);
        benchmark_sink = process_grid_naive(work, BENCHMARK_ROWS);
        clock_gettime(CLOCK_MONOTONIC, &end);
        times[run] = elapsed_seconds(start, end);
    }

    sort_times(times);
    return times[RUNS / 2];
}

static double benchmark_optimized(Tile original[][GRID_COLS],
                                  Tile work[][GRID_COLS]) {
    double times[RUNS];
    int run;

    for (run = 0; run < RUNS; run++) {
        struct timespec start;
        struct timespec end;

        memcpy(work, original,
               (size_t)BENCHMARK_ROWS * sizeof(*work));
        clock_gettime(CLOCK_MONOTONIC, &start);
        benchmark_sink = process_grid_optimized(work, BENCHMARK_ROWS);
        clock_gettime(CLOCK_MONOTONIC, &end);
        times[run] = elapsed_seconds(start, end);
    }

    sort_times(times);
    return times[RUNS / 2];
}

int main(void) {
    Tile (*original)[GRID_COLS];
    Tile (*work)[GRID_COLS];
    double naive_seconds;
    double optimized_seconds;
    double improvement;

    original = malloc((size_t)BENCHMARK_ROWS * sizeof(*original));
    work = malloc((size_t)BENCHMARK_ROWS * sizeof(*work));

    if (original == NULL || work == NULL) {
        fprintf(stderr, "benchmark allocation failed\n");
        free(original);
        free(work);
        return 1;
    }

    fill_grid(original, BENCHMARK_ROWS);

    naive_seconds = benchmark_naive(original, work);
    optimized_seconds = benchmark_optimized(original, work);
    improvement = 100.0 * (naive_seconds - optimized_seconds) / naive_seconds;

    printf("Naive median:     %.6f seconds\n", naive_seconds);
    printf("Optimized median: %.6f seconds\n", optimized_seconds);
    printf("Improvement:      %.1f%%\n", improvement);

    free(original);
    free(work);

    if (optimized_seconds > naive_seconds * 0.80) {
        fprintf(stderr,
                "FAIL: optimized median must be at least 20%% faster\n");
        return 1;
    }

    printf("PASS: performance target reached\n");
    return 0;
}
