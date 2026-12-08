#include "cache_project.h"

void cache_init(Cache *cache,
                int capacity,
                int replacement_policy,
                int write_policy,
                int allocation_policy) {
    cache->capacity = capacity;
    cache->replacement_policy = replacement_policy;
    cache->write_policy = write_policy;
    cache->allocation_policy = allocation_policy;

    for (int i = 0; i < MAX_CACHE_LINES; i++){
        CacheLine *line = &cache->lines[i];
        line->valid = 0;
        line->line_number = -1;
        line->dirty = 0;
        line->inserted_at = 0;
        line->last_used_at = 0;
    }

    cache->clock = 0;

    cache->random_state = 1;

    cache->hits = 0;
    cache->misses = 0;
    cache->evictions = 0;
    cache->write_backs = 0;
    cache->lower_level_writes = 0;
}

int cache_find_line(const Cache *cache, int line_number) {
    for(int i = 0; i < cache->capacity; i++){
        const CacheLine *line = &cache->lines[i];
        if(line->line_number == line_number && line->valid != 0){
            return i;
        }
    }
    return -1;
}

int choose_fifo(const Cache *cache) {
    int minIndex = 0;
    int minInsertedAt = cache->lines[0].inserted_at;
    for(int i = 1; i < cache->capacity; i++){
        int currentInsertedAt = cache->lines[i].inserted_at;
        if(currentInsertedAt < minInsertedAt){
            minInsertedAt = currentInsertedAt;
            minIndex = i;
        }
    }
    return minIndex;
}

int choose_lru(const Cache *cache) {
    int minIndex = 0;
    int mostRecentlyUsed = cache->lines[0].last_used_at;
    for(int i = 1; i < cache->capacity; i++){
        int currentUsedAt = cache->lines[i].inserted_at;
        if(currentUsedAt < mostRecentlyUsed){
            mostRecentlyUsed = currentUsedAt;
            minIndex = i;
        }
    }
    return minIndex;
}

int choose_random(Cache *cache) {
    return supplied_random_slot(cache);
}

void cache_access(Cache *cache, int byte_address, int is_write) {
    // Calculate line number and find its cache slot.
    int line_number = byte_address / CACHE_LINE_BYTES;
    int index = cache_find_line(cache, line_number);
    int hit = index != -1;
    // Count either a hit or a miss.
    if(hit){
        cache->hits++;
    } else {
        cache->misses++;
    }

    // If this is a miss:
    if(!hit){
        // If this is a write AND no-write-allocate:
        if(is_write && cache->allocation_policy == NO_WRITE_ALLOCATE){
            // Increment lower_level_writes.
            cache->lower_level_writes++;
            // Increment clock.
            cache->clock++;
            // Return (there is no cached line to update).
            return;
        }
        // Otherwise, we need to load the line:
        // Search for an invalid/available slot.
        for (int i = 0; i < cache->capacity; i++) {
            if (!cache->lines[i].valid) {
                index = i;
                break;
            }
        }
        // If no invalid slot exists:
        if(index == -1){
            // Choose a victim using the replacement policy.
            int victim = -1;
            if(cache->replacement_policy == REPLACEMENT_FIFO){
                victim = index = choose_fifo(cache);
            } else if (cache->replacement_policy == REPLACEMENT_LRU){
                victim = index = choose_lru(cache);
            } else if (cache->replacement_policy == REPLACEMENT_RANDOM){
                victim = index = choose_random(cache);
            }
            // Increment evictions.
            cache->evictions++;
            // If victim is dirty:
            if(cache->lines[victim].dirty){
                // Increment write_backs.
                cache->write_backs++;
                // Increment lower_level_writes.
                cache->lower_level_writes++;
            }
        }
        // Initialize the selected slot:
        CacheLine *line = &cache->lines[index];
        line->valid = 1;
        line->line_number = line_number;
        line->dirty = 0;
        line->inserted_at = cache->clock;
        line->last_used_at = cache->clock;
    }

    // At this point, the requested line is in the cache, 
    // whether it was originally a hit or a miss.

    // If this is a write:
    if(is_write){
        // If write-through:
        if(cache->write_policy == WRITE_THROUGH){
            // Increment lower_level_writes. Keep the line clean.
            cache->lower_level_writes++;
        } else if (cache->write_policy == WRITE_BACK){
            // Set dirty to 1.
            cache->lines[index].dirty = 1;
        }
    }

    // Update last_used_at to current clock.
    cache->lines[index].last_used_at = cache->clock;
    // Increment clock.
    cache->clock++;
}

void cache_flush(Cache *cache) {
    for(int i = 0; i < cache->capacity; i++){
        CacheLine *line = &cache->lines[i];
        if(line->dirty){
            line->dirty = 0;
            cache->write_backs++;
            cache->lower_level_writes++;
        }
    }
}
