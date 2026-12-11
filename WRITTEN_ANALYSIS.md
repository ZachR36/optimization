# Cache and Optimization Analysis

Name:

## 1. Struct layout

Explain why `Tile` contains padding. Identify each padding region and explain why it exists.

A: There are two alignment rules for storing structs in memory: A - Fields must begin at offsets that satisfy their alignment requirements. Since Tile contains fields of different types, padding is necessary to ensure proper alignment. B - The total size of a struct must be a multiple of its largest alignment requirement. In Tile, the largest alignment requirement is 4 bytes because of the int field, so tail padding is needed.
- There is 1 byte of padding at offset 1. Type is a char, so it only uses byte 1. Values, the next field is an array of shorts, which have a size of 2 and must start at an offset that's a multiple of 2. So the values array must start at byte 2, not byte 1.
- There are 2 bytes of padding at offset 50-51. Checksum is an integer, which has a size of 4 bytes, so it must start at an offset that is a multiple of 4.
- There are 3 bytes of tail padding at offset 57-59. Since its largest alignment requirement is an int, which has size 4, the total size must be a multiple of 4. Without the tail padding, the total size of the tile would be 57 bytes, so the tail padding is needed so that its size is 60 bytes, a multiple of 4.


## 2. Policy report

Run:

```bash
make policy-report
```

Paste the twelve result rows below.

```text
replacement,write policy,store-miss policy,hits,misses,evictions,write backs,lower writes,total cost
FIFO,write-through,write-allocate,21348,540,532,0,8064,452088
FIFO,write-through,no-write-allocate,21240,648,532,0,8064,457488
FIFO,write-back,write-allocate,21348,540,532,540,540,75888
FIFO,write-back,no-write-allocate,21240,648,532,540,648,86688
LRU,write-through,write-allocate,21348,540,532,0,8064,452088
LRU,write-through,no-write-allocate,21240,648,532,0,8064,457488
LRU,write-back,write-allocate,21348,540,532,540,540,75888
LRU,write-back,no-write-allocate,21240,648,532,540,648,86688
Random,write-through,write-allocate,21284,604,596,0,8064,455288
Random,write-through,no-write-allocate,21132,756,588,0,8064,462888
Random,write-back,write-allocate,21284,604,596,593,593,81738
Random,write-back,no-write-allocate,21132,756,588,587,747,97038
```

## 3. Replacement policy

Which replacement policy did you choose in `choose_cache_configuration`? Use your measured hits, misses, and evictions to explain why it was appropriate for this workload. If two policies tied, explain why the access pattern made their decisions equivalent.

I chose to use LRU replacement. In all cases, it had more hits, fewer misses, and fewer evictions than the random policy. 
With write-back and write-allocate, LRU and FIFO both achieved 21,348 hits, 540 misses, and 532 evictions, compared with random replacement's 21,284 hits, 604 misses, and 596 evictions.
The LRU and FIFO policies had equal amounts of hits, misses, and evictions in all cases. The reason is because my implementation of process_grid_optimized_simulated traversed the Tile array sequentially and immediately reused each Tile, rather than going back to an already accessed Tile later on. Because of this approach, older cache lines are generally not needed again, so eviction of old cache lines doesn't affect performance; but random replacement could accidentally evict a cache line that the program is in middle of using, resulting in extra misses.

## 4. Write policy

Did write-through or write-back perform better? Explain the result using dirty bits, repeated writes, write backs, and lower-level writes.

Write-back performed much better than write-through. With write-through, every write to a cache line results in an immediate lower-level write. With write-back, a write to a cached line sets its dirty bit to 1, indicating that the line has been modified but has not yet been written back to memory. Subsequent writes to that line can occur without additional lower-level writes. When the dirty line is eventually evicted or flushed, all of its modifications are written back together.
My optimized implementation performs many consecutive writes to the same cache line before it is evicted, making write-back particularly effective. With LRU and write-allocate, write-through resulted in 8,064 lower-level writes, whereas write-back resulted in only 540 write-backs and 540 lower-level writes. This significantly reduced the total cost from 452,088 to 75,888.

## 5. Store-miss policy

Did write-allocate or no-write-allocate perform better? Explain whether a line written on a miss was reused soon afterward.

Write-allocate performed better than no-write-allocate. Since my optimized implementation processes each Tile completely before moving on to the next one and traverses the Tiles sequentially in memory, a cache line accessed on a write miss is likely to be accessed again soon afterward. Bringing that line into the cache allows subsequent accesses to the same line to be hits. When combined with write-back, it also allows multiple writes to the same line to occur without immediately performing lower-level writes.
With LRU and write-back, write-allocate resulted in 540 misses and 540 lower-level writes, compared to 648 misses and 648 lower-level writes with no-write-allocate. This reduced the total cost from 86,688 to 75,888.

## 6. Program organization

Compare the supplied naive simulated workload with your optimized simulated workload. Explain how your order of accesses changed temporal and spatial locality.

The naive workload separates value updates, checksum calculations, and dirty flag writes into three separate passes through the grid. By the time the program returns to a tile in a later pass, its cache lines may have already been evicted. The optimized workload improves temporal locality by completing all operations on a tile before moving to the next tile, while its cache lines are still likely to be resident.
Additionally, the optimized version accumulates the checksum while updating the values, eliminating twelve unnecessary memory reads per tile. This reduces the number of simulated memory accesses from 50 to 38 per tile. 
It also takes advantage of spatial locality by traversing the Tiles in the order in which they're stored in memory instead of jumping around between rows. This is advantageous because the Tiles occupy only 60 bytes of memory, so some CacheLines will contain data of a current Tile as well as the next one, so it makes sense to use the next Tile while it's still in Cache. 

## 7. 2D traversal

Explain how the real C grid is laid out in memory. Compare the address jump made by moving to the next column with the address jump made by moving to the next row while keeping the same column.

C stores 2D arrays in row-major order, meaning that all the Tiles in a row are stored consecutively in memory, followed immediately by the Tiles in the next row. Moving to the next column within the same row advances the memory address by 60 bytes, since each Tile occupies 60 bytes. Moving to the next row while keeping the same column advances the memory address by 64 × 60 = 3,840 bytes.

By traversing the grid with rows as the outer loop and columns as the inner loop, my implementation takes advantage of spatial locality. Since each cache line contains 64 bytes and each Tile occupies 60 bytes, consecutive Tiles can share a cache line. Traversing the Tiles in memory order allows the program to reuse recently fetched cache lines rather than repeatedly jumping to distant memory addresses.

## 8. Loop unrolling

What loop-control work is performed once per four values in your unrolled checksum but once per value in a normal scalar loop?

In a normal scalar loop, the loop counter must be incremented, the loop condition must be checked, and a jump instruction must determine whether to continue or exit the loop for every value processed. By unrolling the loop to process four values per iteration, this loop-control work only needs to be performed once per four values instead of once per value. Since there are twelve values, the unrolled loop requires only three iterations instead of twelve. This reduces the number of loop-control instructions while performing the same number of additions, reducing instruction overhead.

## 9. SIMD

How many `short` lanes are processed by your 128-bit SSE2 operation? Why do the final four lanes need separate scalar handling?

A `short` occupies 16 bits, so a single 128-bit SSE2 operation can process 128 / 16 = 8 lanes simultaneously. My implementation loads the first eight values and their corresponding deltas into two SIMD variables, adds them using `_mm_add_epi16`, and stores the results back into the values array. This performs eight additions with a single SIMD addition instruction.

Since each Tile contains twelve lanes, the remaining four lanes must be handled separately using scalar addition. Performing another 128-bit SIMD operation would access eight additional lanes when only four remain, resulting in out-of-bounds memory accesses.

## 10. Final benchmark

Paste your result from:

```bash
make benchmark
```

```text
Naive median:     0.043806 seconds
Optimized median: 0.004683 seconds
Improvement:      89.3%
PASS: performance target reached
```

Explain which parts of the speedup come from better memory locality and which parts come from reducing instruction overhead or processing multiple values per instruction.

The optimized implementation reduced the median runtime from 0.043806 seconds to 0.004683 seconds, an improvement of 89.3%.

Part of this speedup comes from better memory locality. By traversing the grid in row-major order, the optimized implementation takes advantage of spatial locality by accessing consecutive Tiles in memory. It also takes advantage of temporal locality by completing all operations on each Tile before moving on to the next one, while the relevant cache lines are still likely to be in the cache. These optimizations reduce the number of expensive cache misses.

The other part of the speedup comes from reducing instruction overhead. Loop unrolling reduces the number of counter increments, condition checks, and jumps needed to calculate each checksum. SIMD allows the program to perform eight additions with a single addition instruction instead of performing eight separate scalar additions. Together, these optimizations allow the program to perform the same computation with fewer instructions and more efficient memory accesses.

## 11. Inlining tradeoff

Would inlining a tiny helper always improve the program? Explain the possible benefit and the possible instruction-cache/code-size cost discussed in lecture.

Inlining a tiny helper function would not necessarily always improve performance. The benefit of inlining is that it eliminates function-call overhead by allowing the compiler to place the function's instructions directly at the location where it is called. This can eliminate the need for call and return instructions and potentially allow the compiler to perform additional optimizations.

However, if a function is called from multiple locations, inlining it can result in multiple copies of the same instructions, increasing the overall code size. This can cause more instruction-cache misses if the program's instructions no longer fit as well in the instruction cache. Therefore, inlining involves a tradeoff between reducing function-call overhead and maintaining good instruction-cache performance.
