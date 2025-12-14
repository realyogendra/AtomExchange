#ifndef LOCK_FREE_QUEUE_H
#define LOCK_FREE_QUEUE_H

#include <atomic>
#include <cstdint>
#include <new>      // For hardware_destructive_interference_size
#include <cassert>
#include <cstdlib>  // For posix_memalign, free
#include <cstring>  // For memset
#include <stdexcept>
#include "utils.h"

// ---------------------------------------------------------------------------
// Hardware Constant Fallback
// ---------------------------------------------------------------------------
#ifdef __cpp_lib_hardware_interference_size
    using std::hardware_destructive_interference_size;
#else
    constexpr std::size_t hardware_destructive_interference_size = 64;
#endif

// ---------------------------------------------------------------------------
// Lock Free Queue Implementation (Raw Pointer / Array Based)
// ---------------------------------------------------------------------------
template<typename T, size_t Size>
class LockFreeQueue {
    static_assert(isPowerOfTwo<Size>(), "Queue Size must be a power of 2");

private:
    // Align individual elements to cache lines to prevent false sharing 
    // between adjacent slots in the array.
    struct alignas(hardware_destructive_interference_size) Element {
        T data;
    };

    // Raw pointer to the contiguous memory block
    Element* buffer;
    
    static constexpr uint64_t MASK = Size - 1;

    // Align head and tail to own cache lines to prevent false sharing
    alignas(hardware_destructive_interference_size) std::atomic<uint64_t> head;
    alignas(hardware_destructive_interference_size) std::atomic<uint64_t> tail;

    // OPTIMIZATION: Shadow Indices (Local Cache) to reduce bus traffic
    alignas(hardware_destructive_interference_size) uint64_t tail_cache;
    alignas(hardware_destructive_interference_size) uint64_t head_cache;

public:
    LockFreeQueue() 
        : head(0), tail(0), tail_cache(0), head_cache(0) 
    {
        // 1. Allocate aligned memory (Huge Page friendly)
        void* ptr = nullptr;
        size_t total_bytes = Size * sizeof(Element);
        
        // Allocate memory aligned to 64 bytes (cache line)
        if (posix_memalign(&ptr, hardware_destructive_interference_size, total_bytes) != 0) {
            throw std::bad_alloc();
        }
        
        buffer = static_cast<Element*>(ptr);

        // 2. Pre-fault memory
        // Iterate and touch every byte to force OS to map physical pages now, 
        // preventing page faults during the critical trading path.
        // This effectively "warms up" the queue.
        std::memset(buffer, 0, total_bytes);
    }

    ~LockFreeQueue() {
        if (buffer) {
            free(buffer);
        }
    }

    // Disable copy/move to prevent double-free logic errors
    LockFreeQueue(const LockFreeQueue&) = delete;
    LockFreeQueue& operator=(const LockFreeQueue&) = delete;

    bool push(const T& item) {
        const uint64_t current_tail = tail.load(std::memory_order_relaxed);
        
        // Shadow Head Check: Use cached value first
        if (current_tail - head_cache >= Size) {
            // Update shadow copy from atomic
            head_cache = head.load(std::memory_order_acquire);
            
            // Re-check with fresh value
            if (current_tail - head_cache >= Size) [[unlikely]] {
                return false; // Full
            }
        }

        // Write to buffer (Raw pointer access)
        buffer[current_tail & MASK].data = item;
        
        tail.store(current_tail + 1, std::memory_order_release);
        return true;
    }

    bool pop(T& item) {
        const uint64_t current_head = head.load(std::memory_order_relaxed);

        // Shadow Tail Check: Use cached value first
        if (current_head >= tail_cache) {
            // Update shadow copy from atomic
            tail_cache = tail.load(std::memory_order_acquire);
            
            // Re-check with fresh value
            if (current_head >= tail_cache) [[unlikely]] {
                return false; // Empty
            }
        }

        // Read from buffer (Raw pointer access)
        item = buffer[current_head & MASK].data;
        
        head.store(current_head + 1, std::memory_order_release);
        return true;
    }
};

#endif // LOCK_FREE_QUEUE_H