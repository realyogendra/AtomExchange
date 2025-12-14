#include <iostream>
#include <thread>
#include <atomic>
#include <cstring>
#include <chrono>
#include <iomanip>

#include "../include/lock_free_queue.h"
#include "../include/memory_pool.h"
#include "../include/utils.h"
#include "../include/types.h"

constexpr size_t QUEUE_SIZE = 65536; // Power of 2, To use bitwise operation instead of mod 
constexpr int PRODUCER_CORE = 0;
constexpr int CONSUMER_CORE = 1;
constexpr int WARMUP_ORDERS = 100'000;
constexpr int BENCHMARK_ORDERS = 1'000'000;

// Order queue instance
LockFreeQueue<Order, QUEUE_SIZE> orderQueue;
std::atomic<bool> stop_benchmark{false};

void producer() {
    pinThread(PRODUCER_CORE);
    
    // Allocate pool. 
    // Since we updated MemoryPool to use posix_memalign + memset, 
    // this will take a moment to initialize (pre-faulting), 
    // ensuring the loop below runs smooth.
    OrderPool pool(WARMUP_ORDERS + BENCHMARK_ORDERS);

    // 1. Warmup Phase
    for (int i = 0; i < WARMUP_ORDERS; ++i) {
        Order* o = pool.allocate();
        o->timestamp = 0; 
        while (!orderQueue.push(*o)) { _mm_pause(); }
    }

    // 2. Benchmark Phase
    for (int i = 0; i < BENCHMARK_ORDERS; ++i) {
        Order* order = pool.allocate();
        order->orderId = i;
        order->price = 100.0 + (i * 0.01);
        
        // Timestamp immediately before push
        order->timestamp = rdtscp();

        // Hot Path
        int attempts = 0;
        while (!orderQueue.push(*order)) [[unlikely]] {
            _mm_pause(); 
            attempts++;
            if (attempts > 10000000) {
                std::cerr << "CRITICAL: Queue jammed. Consumer too slow.\n";
                exit(1); 
            }
        }
    }
    
    stop_benchmark.store(true, std::memory_order_release);
}

void consumer() {
    pinThread(CONSUMER_CORE);
    Order tempOrder;
    uint64_t total_latency = 0;
    uint64_t count = 0;

    // Consume until producer stops AND queue is empty
    while (!stop_benchmark.load(std::memory_order_acquire) || count < BENCHMARK_ORDERS) {
        if (orderQueue.pop(tempOrder)) {
            // Check if this is a warmup order (timestamp 0)
            if (tempOrder.timestamp == 0) {
                continue;
            }

            uint64_t now = rdtscp();
            // Simple difference (handles wrap-around for unsigned automatically)
            uint64_t latency = now - tempOrder.timestamp;
            
            total_latency += latency;
            count++;

            // Prevent compiler optimization of the read
            asm volatile("" :: "r"(tempOrder.price) : "memory");
        } else {
            _mm_pause(); 
        }
    }

    if (count > 0) {
        double avg_cycles = static_cast<double>(total_latency) / count;
        std::cout << "------------------------------------------------\n";
        std::cout << "Optimization: Raw Pointers + Shadow Indices\n";
        std::cout << "Processed: " << count << " orders\n";
        std::cout << "Avg Latency: " << std::fixed << std::setprecision(2) << avg_cycles << " CPU cycles\n";
        std::cout << "Est. Time  : " << (avg_cycles / 3.0) << " ns (assuming 3GHz)\n";
        std::cout << "------------------------------------------------\n";
    }
}

int main() {
    std::cout << "Starting High-Frequency Trading Simulation...\n";
    std::thread t1(producer);
    std::thread t2(consumer);
    t1.join();
    t2.join();
    return 0;
}