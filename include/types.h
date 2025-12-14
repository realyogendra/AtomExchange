#ifndef TYPES_H
#define TYPES_H

#include <cstdint>

#pragma pack(push, 1)

enum class Side : char {
    BUY = 'B',
    SELL = 'S'
};

struct Order {
    uint64_t orderId;     // 8
    uint64_t timestamp;   // 8
    double price;         // 8
    uint32_t quantity;    // 4
    Side side;            // 1
    char symbol[4];       // 4
    // Total used: 33 bytes.
    
    // PADDING: Pad to 64 bytes (Cache Line) to ensure that when we 
    // copy this into the RingBuffer, it aligns perfectly and doesn't 
    // trigger two cache line fetches for one read.
    uint8_t _padding[31]; 
};

#pragma pack(pop)

static_assert(sizeof(Order) == 64, "Order struct must be 64 bytes to align with cache lines.");

#endif // TYPES_H