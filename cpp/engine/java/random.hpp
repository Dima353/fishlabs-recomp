// java.util.Random, bit-exact (48-bit LCG).
#pragma once
#include <chrono>
#include <cstdint>

namespace java {

class Random {
public:
    Random() : Random(int64_t(std::chrono::steady_clock::now().time_since_epoch().count()) ^ 0x5DEECE66DLL * 181783497276652981LL) {}
    explicit Random(int64_t seed) { setSeed(seed); }
    void setSeed(int64_t seed) { seed_ = (uint64_t(seed) ^ 0x5DEECE66DULL) & MASK; }

    int nextInt() { return next(32); }
    // Java throws IllegalArgumentException for bound <= 0; callers never pass it (see uses).
    int nextInt(int bound) {
        if (bound <= 0) return 0;
        if ((bound & -bound) == bound) return int((int64_t(bound) * int64_t(next(31))) >> 31);
        int bits, val;
        do {
            bits = next(31);
            val = bits % bound;
        } while (bits - val + (bound - 1) < 0);
        return val;
    }
    int64_t nextLong() { return (int64_t(next(32)) << 32) + next(32); }
    bool nextBoolean() { return next(1) != 0; }

private:
    static constexpr uint64_t MASK = (1ULL << 48) - 1;
    uint64_t seed_ = 0;
    int next(int bits) {
        seed_ = (seed_ * 0x5DEECE66DULL + 0xBULL) & MASK;
        return int32_t(uint32_t(seed_ >> (48 - bits)));
    }
};

} // namespace java
