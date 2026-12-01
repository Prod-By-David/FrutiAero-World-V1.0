// Small deterministic PCG32 generator (same seed -> same world on every platform).
#pragma once
#include <cstdint>

namespace fruti {

class Rng {
public:
    explicit Rng(uint64_t seed = 1) {
        state_ = 0;
        inc_ = (54u << 1u) | 1u;
        next();
        state_ += seed;
        next();
    }
    uint32_t next() {
        const uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + inc_;
        const uint32_t xorshifted = static_cast<uint32_t>(((old >> 18u) ^ old) >> 27u);
        const uint32_t rot = static_cast<uint32_t>(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((~rot + 1u) & 31u));
    }
    // Uniform in [0, 1).
    float uni() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    float range(float a, float b) { return a + (b - a) * uni(); }
    int rangei(int a, int b) { return a + static_cast<int>(next() % static_cast<uint32_t>(b - a + 1)); }

private:
    uint64_t state_ = 0, inc_ = 1;
};

}  // namespace fruti
