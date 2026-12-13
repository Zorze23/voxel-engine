#pragma once
#include "core/Chunk.hpp"
#include "core/Noise.hpp"

#include <cstdint>

namespace vox {

// Turns a seed into terrain. Deterministic and read-only after construction,
// so worker threads can call it concurrently without locks.
class TerrainGenerator {
public:
    explicit TerrainGenerator(uint32_t seed);

    // Height of the topmost solid block at world column (wx, wz).
    int heightAt(int wx, int wz) const;

    // Fills a chunk (uses chunk.pos to know where it is in the world).
    void generate(Chunk& chunk) const;

    uint32_t seed() const { return seed_; }

    static constexpr int kSandLevel = 42;
    static constexpr int kSnowLevel = 82;

private:
    void placeTree(Chunk& chunk, int lx, int ground, int lz, uint32_t h) const;

    uint32_t seed_;
    Perlin noise_;
};

} // namespace vox
