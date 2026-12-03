# COM2113 Cache and Optimization Capstone

## What you are building

This assignment has two connected halves.

### Half 1: a simulated cache

You will build a small software model of a cache. The simulator will track:

- cache hits and misses;
- FIFO, LRU, and random replacement;
- dirty lines;
- write-through and write-back;
- write-allocate and no-write-allocate;
- flushing;
- a simple total memory-cost score.

The simulator does **not** store the actual grid data. The normal C array stores the data. Your cache model only records which cache lines are present and what would happen when the program reads or writes an address.

### Half 2: a faster real C program

You will then optimize an actual C workload by applying the lecture ideas about:

- 2D array traversal;
- spatial and temporal locality;
- loop unrolling;
- basic SSE2 SIMD;
- optional inlining of very small helpers.

The optimized versions must produce exactly the same result as the supplied naive versions.

This is a two-week capstone. Complete the modules in order and run the test for each module before continuing.

---

## Environment

The repository is intended for the course GitHub Codespaces devcontainer:

```json
{
  "name": "COM2113",
  "image": "mcr.microsoft.com/devcontainers/base:ubuntu",
  "postCreateCommand": "sudo apt-get update && sudo apt-get install -y build-essential gdb valgrind strace nasm binutils make gcc-multilib g++-multilib"
}
```

The SIMD module uses SSE2 intrinsics from `<emmintrin.h>`. SSE2 is available in the x86-64 Codespaces environment used for this course.

---

## Files you may edit

Edit only these five files:

```text
src/layout.c
src/cache.c
src/simulated.c
src/optimization.c
WRITTEN_ANALYSIS.md
```

Do not edit:

```text
include/cache_project.h
src/supplied.c
tests/
tools/
bench/
Makefile
```

Changing supplied files can make your local results misleading and will not change the grading tests.

---

## Recommended order

| Step | Main file | Goal | Test command |
|---|---|---|---|
| 1 | `src/layout.c` | Determine struct offsets and grid byte addresses | `make test-layout` |
| 2 | `src/cache.c` | Initialize the cache and detect hits/misses | `make test-cache-core` |
| 3 | `src/cache.c` | Implement FIFO, LRU, and random victims | `make test-replacement` |
| 4 | `src/cache.c` | Implement stores, dirty bits, and flushing | `make test-write-policies` and `make test-flush` |
| 5 | Read `src/supplied.c` | Understand the deliberately poor baseline | no new code |
| 6 | `src/simulated.c` | Improve simulated memory behavior and choose policies | `make test-simulated-correctness` and `make test-simulated-performance` |
| 7 | `src/optimization.c` | Improve real 2D traversal locality | `make test-locality` |
| 8 | `src/optimization.c` | Unroll a checksum loop | `make test-unrolling` |
| 9 | `src/optimization.c` | Add eight `short` values with SSE2 | `make test-simd` |
| 10 | `src/optimization.c` | Combine the real optimizations | `make test-final` and `make benchmark` |

Run every correctness test with:

```bash
make test
```

Compare every supported cache-policy combination with:

```bash
make policy-report
```

Measure real runtime with:

```bash
make benchmark
```

---

# The data model: a 2D grid of `Tile` objects

The workload processes this struct:

```c
typedef struct {
    char type;
    short values[12];
    short deltas[12];
    int checksum;
    char dirty;
} Tile;
```

Conceptually, the program works with a rectangular grid:

```text
                    column
                 0       1       2       3       4
             +-------+-------+-------+-------+-------+
row 0        | [0][0]| [0][1]| [0][2]| [0][3]| [0][4]|
             +-------+-------+-------+-------+-------+
row 1        | [1][0]| [1][1]| [1][2]| [1][3]| [1][4]|
             +-------+-------+-------+-------+-------+
row 2        | [2][0]| [2][1]| [2][2]| [2][3]| [2][4]|
             +-------+-------+-------+-------+-------+
```

C stores one complete row before the next row. The same grid appears in memory as one flat sequence:

```text
flat index:    0       1       2       3       4       5       6       7       8       9
             [0][0]  [0][1]  [0][2]  [0][3]  [0][4]  [1][0]  [1][1]  [1][2]  [1][3]  [1][4]
```

Therefore, `grid[1][2]` is the eighth tile in memory and has flat index 7.

## Why two function signatures look different

The simulated workload receives:

```c
Tile *grid
```

It is still logically a 2D grid. Because the number of columns is supplied at runtime, the program refers to tile `[row][column]` through the corresponding position in the flat array.

The real workload receives:

```c
Tile grid[][GRID_COLS]
```

Here, the compiler already knows that every row contains exactly `GRID_COLS` tiles, so ordinary `grid[row][column]` syntax works directly.

Both forms use the same row-major memory order shown above.

---

# Required workload result

For every tile in the grid:

1. Update all twelve lanes:

   ```text
   values[lane] = values[lane] + deltas[lane]
   ```

2. Set `checksum` to the sum of the twelve **updated** values.
3. Set `dirty` to `1`.
4. Leave `type` and every element of `deltas` unchanged.

The real workload functions also return the sum of every tile's checksum.

The tests use values for which every addition fits in a signed `short`. You do not need to handle signed-short overflow.

## Worked arithmetic example

Suppose one tile begins with:

```text
values = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}
deltas = {10, -1, 20, -2, 30, -3, 40, -4, 50, -5, 60, -6}
dirty = 0
```

Each lane is independent:

```text
lane 0:   1 + 10 = 11
lane 1:   2 + -1 = 1
lane 2:   3 + 20 = 23
lane 3:   4 + -2 = 2
lane 4:   5 + 30 = 35
lane 5:   6 + -3 = 3
lane 6:   7 + 40 = 47
lane 7:   8 + -4 = 4
lane 8:   9 + 50 = 59
lane 9:  10 + -5 = 5
lane 10: 11 + 60 = 71
lane 11: 12 + -6 = 6
```

The updated values are:

```text
{11, 1, 23, 2, 35, 3, 47, 4, 59, 5, 71, 6}
```

The checksum is:

```text
11 + 1 + 23 + 2 + 35 + 3 + 47 + 4 + 59 + 5 + 71 + 6 = 267
```

The final tile has `checksum = 267` and `dirty = 1`.

This example explains the required output only. It does not prescribe how your optimized loops must be organized.

---

# Module 1 — Struct layout and byte addresses

Implement every function in `src/layout.c`.

The cache simulator works with byte addresses, so you first need to determine:

- the total size of one `Tile`;
- the byte offset of each field inside one `Tile`;
- the byte offset of a tile inside the complete grid;
- the byte offset of a particular `short` lane inside `values` or `deltas`.

## Layout rules to use

Use the x86-64 layout rules from lecture:

- `char` occupies 1 byte and may start at any byte address;
- `short` occupies 2 bytes and starts at an address divisible by 2;
- `int` occupies 4 bytes and starts at an address divisible by 4;
- array elements are contiguous;
- a struct may contain padding between fields;
- the total struct size is padded so that another struct in an array begins with proper alignment.

You may use ordinary arithmetic and `sizeof`. Do not use `offsetof`.

## Functions and exact meaning

```c
int tile_size_bytes(void);
```

Return the number of bytes occupied by one complete `Tile`, including any padding.

```c
int tile_type_offset(void);
int tile_values_offset(void);
int tile_deltas_offset(void);
int tile_checksum_offset(void);
int tile_dirty_offset(void);
```

Each function returns the byte offset of that field from the beginning of one `Tile`. The first byte of the tile is offset 0.

```c
long tile_byte_offset(int row, int column, int columns);
```

Return the byte offset of tile `[row][column]` from the beginning of the whole grid.

```c
long value_byte_offset(int row, int column, int lane, int columns);
long delta_byte_offset(int row, int column, int lane, int columns);
```

Return the byte offset of one specific `short` lane from the beginning of the whole grid.

```c
long checksum_byte_offset(int row, int column, int columns);
long dirty_byte_offset(int row, int column, int columns);
```

Return the byte offset of that field in tile `[row][column]` from the beginning of the whole grid.

The tests use valid nonnegative row, column, and lane values. You do not need to perform bounds checking.

## Baby padding example using a different struct

This example is **not** the assignment's `Tile` and does not reveal the required `Tile` offsets.

```c
typedef struct {
    char tag;
    int score;
    char flag;
} Baby;
```

A valid layout is:

```text
offset 0:      tag
 offsets 1-3:  padding so score starts at a multiple of 4
 offsets 4-7:  score
 offset 8:     flag
 offsets 9-11: tail padding so the next Baby begins at a multiple of 4
```

Therefore this unrelated baby struct occupies 12 bytes. Apply the same alignment rules yourself to the actual `Tile` declaration.

## Baby 2D tile-address example

The diagram below uses a **hypothetical tile size of 16 bytes** only to demonstrate 2D indexing. It is not the size of the assignment's `Tile`.

For a grid with five columns:

```text
                    column
                 0         1         2         3         4
             +---------+---------+---------+---------+---------+
row 0        | index 0 | index 1 | index 2 | index 3 | index 4 |
             +---------+---------+---------+---------+---------+
row 1        | index 5 | index 6 | index 7 | index 8 | index 9 |
             +---------+---------+---------+---------+---------+
                                  ^
                                  |
                              tile [1][2]
```

To locate `[1][2]`:

```text
one complete earlier row: 5 tiles
then move two more tiles into row 1
flat index: 5 + 2 = 7
```

If each tile in this baby example occupied 16 bytes:

```text
byte offset = 7 × 16 = 112
```

For the actual function, replace the hypothetical 16 with the `Tile` size you calculated.

## Baby lane-address example

Suppose an unrelated struct begins at byte 112, one of its `short` arrays begins 4 bytes into the struct, and you want lane 3:

```text
three earlier short elements: 3 × 2 = 6 bytes
lane address: 112 + 4 + 6 = 122
```

For the real assignment, use the actual tile start and actual field offset that you determine.

Run:

```bash
make test-layout
```

---

# Module 2 — Cache simulator core

Implement these functions in `src/cache.c`:

```c
void cache_init(Cache *cache,
                int capacity,
                int replacement_policy,
                int write_policy,
                int allocation_policy);

int cache_find_line(const Cache *cache, int line_number);

void cache_access(Cache *cache, int byte_address, int is_write);
```

## Simplified cache model

The simulator is intentionally simpler than a real CPU cache:

- it is fully associative;
- it holds at most `capacity` complete cache lines;
- one cache line contains `CACHE_LINE_BYTES` bytes;
- the cache starts empty;
- dividing a byte address by `CACHE_LINE_BYTES` identifies its line number;
- only slots `0` through `capacity - 1` are active;
- the simulator stores metadata, not the actual bytes from the grid.

The assignment supplies valid capacities from 1 through `MAX_CACHE_LINES`.

## `cache_init` requirements

After initialization:

- the requested capacity and three policies are stored;
- every cache slot is invalid and clean;
- the logical clock starts at 0;
- all statistics start at 0;
- `random_state` starts at 1 so the supplied random helper behaves deterministically.

## `cache_find_line` requirements

Search only the active cache slots.

- Return the slot index when a valid slot contains `line_number`.
- Return `-1` when the line is absent.

## `cache_access` input

```c
is_write == 0  means a read
is_write == 1  means a write
```

Every call represents exactly one logical memory access by the simulated workload.

For each call, your function must:

1. identify the requested cache line;
2. count exactly one hit or one miss;
3. apply the selected write and allocation policies;
4. load a missing line when the policy requires it;
5. evict a victim if a new line must enter a full cache;
6. write back a dirty victim before replacing it;
7. update the line's timing metadata;
8. advance the logical clock exactly once.

Modules 3 and 4 define the victim and write-policy behavior in more detail.

## Statistics

Maintain:

```text
hits
misses
evictions
write_backs
lower_level_writes
```

Definitions:

- `hits`: requested line was already present;
- `misses`: requested line was absent;
- `evictions`: a valid resident line was removed to make room;
- `write_backs`: a dirty cached line was pushed to the lower level;
- `lower_level_writes`: any write sent to the lower memory level, whether immediately or during write-back.

## Baby hit/miss example

Assume a 64-byte line and an empty cache.

Read byte 4:

```text
4 / 64 = line 0
line 0 is absent -> miss
```

Then read byte 28:

```text
28 / 64 = line 0
line 0 is already present -> hit
```

After both accesses:

```text
hits = 1
misses = 1
```

## Baby boundary example

If line 0 is cached:

```text
byte 63 belongs to line 0 -> hit
byte 64 belongs to line 1 -> miss
```

The addresses differ by one byte but lie in different cache lines.

Run:

```bash
make test-cache-core
```

---

# Module 3 — Replacement policies

Implement:

```c
int choose_fifo(const Cache *cache);
int choose_lru(const Cache *cache);
int choose_random(Cache *cache);
```

These functions are called only when the active cache slots are full and a victim is required.

## Timing fields

Each `CacheLine` contains:

```text
inserted_at   time at which the line most recently entered the cache
last_used_at  time at which the line was most recently accessed
```

When a line is first loaded, both fields receive the current clock value.

On a hit:

- update `last_used_at`;
- do not change `inserted_at`.

## Policy contracts

- FIFO returns the slot whose line has the smallest `inserted_at`.
- LRU returns the slot whose line has the smallest `last_used_at`.
- Random returns `supplied_random_slot(cache)`.

If timestamps tie, return the lowest matching slot index.

Do not write your own random-number generator.

## Baby example: FIFO and LRU disagree

Capacity is three lines. Access:

```text
A, B, C, A, D
```

After `A, B, C`, the cache is full. The second A is a hit.

When D arrives:

- FIFO removes A because A entered first; the hit did not change arrival order.
- LRU removes B because A was just used and B is now the least recently used line.

Run:

```bash
make test-replacement
```

---

# Module 4 — Stores, dirty bits, and flushing

Finish the write-related behavior in `cache_access` and implement:

```c
void cache_flush(Cache *cache);
```

Your simulator supports:

```text
write-through or write-back
combined with
write-allocate or no-write-allocate
```

## Required policy behavior

### Read hit

- Count a hit.
- Update recency.
- Do not change dirty state.

### Read miss

- Count a miss.
- Load the requested line.
- If the cache is full, evict according to the selected replacement policy.

### Write hit with write-through

- Count a hit.
- Keep the cached line clean.
- Increment `lower_level_writes` because the write is sent downward immediately.

### Write hit with write-back

- Count a hit.
- Mark the cached line dirty.
- Do not write downward yet.

### Write miss with no-write-allocate

- Count a miss.
- Do not load the line into the cache.
- Send the write directly downward, so increment `lower_level_writes`.

This behavior is the same whether the cache's write policy is labeled write-through or write-back, because the missed line never becomes resident.

### Write miss with write-allocate

- Count a miss.
- Load the line, evicting a victim if needed.
- Perform the write using the selected write-through or write-back rule.

### Dirty eviction

Before replacing a dirty victim:

- increment `write_backs`;
- increment `lower_level_writes`.

A clean victim can be discarded without either increment.

## `cache_flush` requirements

For each valid dirty line:

- count one write-back;
- count one lower-level write;
- mark the line clean.

Flushing does not invalidate or remove any line. Flushing an already clean cache changes no counters.

## Baby write-through example

A cached line receives three stores:

```text
three stores -> three immediate lower-level writes
```

## Baby write-back example

A cached line receives three stores and remains resident:

```text
before flush or eviction:
    line is dirty
    lower-level writes from these stores = 0

when the line is flushed once:
    one write-back
    one lower-level write
```

## Baby no-write-allocate example

The cache starts empty. Store to byte 100:

```text
100 / 64 = line 1
line 1 is absent
no-write-allocate bypasses the cache
```

A later store to byte 104 misses again because line 1 was never loaded.

Run:

```bash
make test-write-policies
make test-flush
```

---

# Module 5 — Read the supplied naive workload

Do not modify `process_grid_naive_simulated` or `process_grid_naive` in `src/supplied.c`.

Both functions perform the required arithmetic correctly, but they intentionally use a poor organization:

- one complete pass updates `values`;
- a later complete pass calculates `checksum`;
- a final complete pass sets `dirty`;
- each pass advances through columns before rows.

Read both functions before implementing Modules 6 and 7.

## What the simulated version is doing

The simulated version holds the real tile data in a flat `Tile *grid`, but treats it as the logical 2D grid described earlier.

For every actual field read or write, it calls `cache_access` with the matching byte address. For example, updating one lane logically performs:

```text
read the old value
read the corresponding delta
write the updated value
```

Each of those three memory operations requires one simulator access.

## Dependency example

Suppose a tile begins with:

```text
values[0] = 3
values[1] = 5
deltas[0] = 2
deltas[1] = -1
```

After updating:

```text
values[0] = 3 + 2 = 5
values[1] = 5 + -1 = 4
```

The checksum must use 5 and 4, not the original 3 and 5. You may reorder work only when the final dependency remains correct.

---

# Module 6 — Optimize the simulated workload and choose policies

Implement in `src/simulated.c`:

```c
void process_grid_optimized_simulated(Tile *grid,
                                      int rows,
                                      int columns,
                                      Cache *cache);

CacheChoice choose_cache_configuration(void);
```

## Part A: `process_grid_optimized_simulated`

Your function must perform the same logical work as the supplied simulated version.

For each tile it must:

- read each old `values` lane;
- read each corresponding `deltas` lane;
- write each updated `values` lane;
- write the final `checksum` once;
- write `dirty` once;
- leave `type` and `deltas` unchanged.

Every one of those logical reads and writes must call `cache_access` exactly once with the correct byte address and read/write flag. Do not omit simulator calls, add fake accesses, or call the simulator for local variables.

Across one tile, this means the simulator observes:

```text
12 value reads
12 delta reads
12 value writes
1 checksum write
1 dirty write
```

You may change the order in which tiles and operations are visited as long as the final data is identical and every logical access is recorded.

The tests include zero-sized and differently shaped grids. Do not hardcode the public dimensions.

## Part B: `choose_cache_configuration`

Return one supported constant for each category:

```text
replacement: REPLACEMENT_FIFO, REPLACEMENT_LRU, or REPLACEMENT_RANDOM
write:       WRITE_THROUGH or WRITE_BACK
allocation:  WRITE_ALLOCATE or NO_WRITE_ALLOCATE
```

Use `make policy-report` to compare all twelve combinations on your optimized access pattern. Select a combination based on measured behavior, then explain the choice in `WRITTEN_ANALYSIS.md`.

## Correctness target

Your optimized simulated function must match the supplied naive simulated function for every tile field:

- updated `values`;
- unchanged `deltas`;
- unchanged `type`;
- correct `checksum`;
- `dirty == 1`.

## Simulated performance target

The grading workload uses a grid larger than the toy examples and an eight-line cache. The supplied cost helper uses:

```text
total cost = accesses + 50 × misses + 50 × lower-level writes
```

Your result must satisfy both:

1. optimized cost is at most 60% of the supplied naive cost;
2. your chosen policy combination is within 5% of the best supported combination for your optimized access order.

The test does not require one particular policy when several choices tie or perform nearly identically.

## Baby example: same arithmetic, different cache behavior

These two programs could both transform:

```text
values = {4, 8}
deltas = {1, -3}
```

into:

```text
updated values = {5, 5}
partial checksum = 10
```

The simulator can still assign different costs if one version promptly reuses recently loaded lines while another waits until a later full-grid pass.

Run:

```bash
make test-simulated-correctness
make test-simulated-performance
make policy-report
```

---

# Module 7 — Optimize real 2D traversal and locality

Implement:

```c
long process_grid_locality(Tile grid[][GRID_COLS], int rows);
```

This function works on an actual C 2D array. It does not call the cache simulator.

## Required result

For every row from `0` through `rows - 1` and every column from `0` through `GRID_COLS - 1`:

- update all twelve `values` lanes;
- calculate `checksum` from the updated lanes;
- set `dirty` to 1;
- leave `type` and `deltas` unchanged;
- add the tile's checksum to the returned `long` total.

For `rows == 0`, return 0 and access no tiles.

You may reorganize loops and use local variables, but you may not call `process_grid_naive`.

## Memory-order reminder

For `GRID_COLS == 64`, memory order is:

```text
grid[0][0], grid[0][1], ..., grid[0][63],
grid[1][0], grid[1][1], ..., grid[1][63], ...
```

Moving from `[row][column]` to `[row][column + 1]` moves to the next `Tile` in memory.

Moving from `[row][column]` to `[row + 1][column]` skips over the remainder of one row and lands one full row later.

Your goal is to organize the correct computation in a way that better uses recently fetched cache lines. The README deliberately does not prescribe the exact loop nest.

Run:

```bash
make test-locality
```

---

# Module 8 — Loop unrolling

Implement:

```c
int sum_values_unrolled(const short values[TILE_LANES]);
```

Requirements:

- return the sum of all twelve elements;
- process four elements per loop iteration;
- do not call another summing function;
- do not read beyond the twelve-element array.

The four-at-a-time grouping changes loop-control overhead, not the arithmetic result.

## Worked example

```text
values = {
    5, -2, 7, 10,
   -4,  3, 1,  8,
    6, -9, 2,  4
}
```

Group the arithmetic into fours:

```text
first group:   5 + -2 + 7 + 10 = 20
second group: -4 +  3 + 1 +  8 = 8
third group:   6 + -9 + 2 +  4 = 3

20 + 8 + 3 = 31
```

Therefore the function returns 31 for this input.

Run:

```bash
make test-unrolling
```

---

# Module 9 — Basic SSE2 SIMD

Implement:

```c
void add_values_simd(short values[TILE_LANES],
                     const short deltas[TILE_LANES]);
```

Requirements:

- update `values` in place;
- process lanes 0 through 7 with one 128-bit packed addition;
- process lanes 8 through 11 with ordinary scalar C;
- do not modify `deltas`;
- do not read or write outside either twelve-element array.

Use only the lecture SIMD type and intrinsics:

```c
__m128i
_mm_loadu_si128
_mm_add_epi16
_mm_storeu_si128
```

The header `<emmintrin.h>` is already included. Do not assume either array is aligned to a 16-byte boundary; use the unaligned load/store forms listed above.

## Worked lane example

For the first eight lanes:

```text
values = {1, 2, 3, 4, 5, 6, 7, 8}
deltas = {10, -1, 20, -2, 30, -3, 40, -4}
```

The packed instruction still performs separate lane calculations:

```text
1 + 10 = 11
2 + -1 = 1
3 + 20 = 23
4 + -2 = 2
5 + 30 = 35
6 + -3 = 3
7 + 40 = 47
8 + -4 = 4
```

The first eight output lanes are:

```text
{11, 1, 23, 2, 35, 3, 47, 4}
```

No lane shares arithmetic with a neighboring lane.

Run:

```bash
make test-simd
```

---

# Module 10 — Final optimized real program

Implement:

```c
long process_grid_optimized(Tile grid[][GRID_COLS], int rows);
```

The final function must produce the same grid and return value as `process_grid_naive`.

It must use the work completed in earlier modules:

- call `add_values_simd` to update a tile's twelve values;
- call `sum_values_unrolled` to calculate the tile checksum;
- traverse the 2D grid with good locality;
- write `checksum` and `dirty` correctly;
- accumulate and return every checksum.

For `rows == 0`, return 0.

You may use `static inline` for tiny private helpers in `src/optimization.c`, but it is optional. Do not replace the required public helpers with unrelated SIMD operations or compiler-specific features.

## Correctness target

```bash
make test-final
```

The test compares:

- the returned total;
- every `values` lane;
- every `deltas` lane;
- `type`;
- `checksum`;
- `dirty`.

A fast implementation that changes the required result is incorrect.

## Runtime target

```bash
make benchmark
```

The benchmark uses the median of five runs and requires:

```text
optimized median runtime <= 80% of naive median runtime
```

In other words, the optimized implementation must be at least 20% faster under the supplied benchmark.

The benchmark compiles both versions with the same optimization settings and disables automatic compiler vectorization so the supplied naive implementation does not silently receive the SIMD work assigned to you.

---

# Allowed techniques

You may use:

- ordinary `for` and `while` loops;
- arrays and 2D arrays;
- pointers and struct field access;
- local scalar variables;
- integer arithmetic;
- `sizeof`;
- the constants and structs in `cache_project.h`;
- the four SSE2 intrinsics listed in Module 9;
- `static inline` for tiny private helpers;
- supplied assignment functions.

# Forbidden techniques

Do not use:

- `offsetof`;
- compiler builtins such as `__builtin_*`;
- AVX, AVX2, AVX-512, or any SIMD intrinsic not listed in Module 9;
- threads, processes, or OpenMP;
- inline assembly;
- compiler vector types;
- prefetch instructions or intrinsics;
- compiler-specific alignment attributes;
- cache-control system calls;
- a second full-size grid or full-size temporary array;
- changes to the naive implementation, tests, benchmark, or cost formula;
- omitted or fake `cache_access` calls;
- hardcoded outputs, benchmark dimensions, cache statistics, or policy-report answers.

The goal is to improve locality and instruction structure using the techniques from lecture, not to bypass the workload.

---

# Written analysis

Complete `WRITTEN_ANALYSIS.md` after the code passes.

Your explanation must connect measured behavior to the program. Use these terms accurately:

- cache line;
- hit and miss;
- temporal locality;
- spatial locality;
- working set;
- FIFO, LRU, or random replacement;
- dirty bit;
- write-through or write-back;
- write-allocate or no-write-allocate;
- flush;
- loop unrolling;
- SIMD lane;
- function-call overhead or inlining.

Do not merely say one version is “more optimized.” Explain which access order, cache event, or instruction pattern changed and why that affects the result.
