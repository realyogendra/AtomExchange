#ifndef UTILS_H
#define UTILS_H

#include <pthread.h>
#include <sched.h>
#include <iostream>
#include <cstdint>
#include <x86intrin.h> // For __rdtscp, _mm_pause
#include <bit>         // C++20 for std::has_single_bit

// 1. Core Pinning
inline void pinThread(int core_id) {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(core_id, &cpuset);
    pthread_t current_thread = pthread_self();
    if (pthread_setaffinity_np(current_thread, sizeof(cpu_set_t), &cpuset) != 0) {
        std::cerr << "Error: Failed to pin thread to core " << core_id << std::endl;
    }
}

// 2. High-Precision Timing (Serialization Barrier)
inline uint64_t rdtscp() {
    unsigned int dummy;
    return __rdtscp(&dummy); 
}

// 3. Power of 2 Check (Compile-time)
template <size_t S>
constexpr bool isPowerOfTwo() {
    return (S > 0) && ((S & (S - 1)) == 0);
}

#endif // UTILS_H