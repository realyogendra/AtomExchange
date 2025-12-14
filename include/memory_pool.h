#ifndef MEMORY_POOL_H
#define MEMORY_POOL_H

#include <cstddef>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <cstring>
#include "types.h"

// Simple Arena Allocator using Raw Pointers
class OrderPool {
private:
    Order* pool;
    size_t next_index;
    size_t capacity;

public:
    explicit OrderPool(size_t size) : next_index(0), capacity(size) {
        void* ptr = nullptr;
        // Allocate aligned memory for the pool
        // 64-byte alignment matches the cache line and the Order struct size
        if (posix_memalign(&ptr, 64, size * sizeof(Order)) != 0) {
            throw std::bad_alloc();
        }
        pool = static_cast<Order*>(ptr);

        // Pre-fault the memory pool to prevent latency spikes on first access
        std::memset(pool, 0, size * sizeof(Order));
    }

    ~OrderPool() {
        if (pool) {
            free(pool);
        }
    }

    // Returns pointer to next slot. 
    inline Order* allocate() {
        if (next_index >= capacity) [[unlikely]] {
            next_index = 0; // Wrap around
        }
        return &pool[next_index++];
    }

    void reset() {
        next_index = 0;
    }
};

#endif // MEMORY_POOL_H