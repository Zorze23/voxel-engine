#pragma once
#include <array>
#include <cstdint>

namespace vox {

// Classic 2D Perlin gradient noise, seeded, implemented from scratch.
class Perlin {
public:
    explicit Perlin(uint32_t seed);

    // Single octave, roughly in [-1, 1].
    float noise2(float x, float y) const;

    // Fractal Brownian motion: several octaves summed, normalized to ~[-1, 1].
    float fbm2(float x, float y, int octaves, float lacunarity = 2.0f, float gain = 0.5f) const;

private:
    std::array<uint8_t, 512> perm_{};
};

// Fast integer hashes for deterministic "randomness" (tree placement, color jitter).
inline uint32_t hash2(int x, int z, uint32_t seed) {
    uint32_t h = seed ^ 0x9E3779B9u;
    h ^= uint32_t(x) * 0x27D4EB2Du;
    h = (h ^ (h >> 15)) * 0x85EBCA6Bu;
    h ^= uint32_t(z) * 0x165667B1u;
    h = (h ^ (h >> 13)) * 0xC2B2AE35u;
    return h ^ (h >> 16);
}

inline uint32_t hash3(int x, int y, int z) {
    return hash2(x, z, uint32_t(y) * 0x7FEB352Du);
}

} // namespace vox
