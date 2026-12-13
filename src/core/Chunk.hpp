#pragma once
#include "core/Block.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace vox {

// Chunk dimensions in blocks. 16 x 128 x 16 = 32,768 blocks = 32 KB per chunk.
constexpr int CX = 16;
constexpr int CY = 128;
constexpr int CZ = 16;

// Floor division / modulo that behave correctly for negative world coordinates
// (e.g. block x = -1 belongs to chunk -1, local x 15).
inline int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
inline int floorMod(int a, int b) { int m = a % b; return m < 0 ? m + b : m; }

struct ChunkPos {
    int x = 0, z = 0;
    bool operator==(const ChunkPos& o) const { return x == o.x && z == o.z; }
    bool operator!=(const ChunkPos& o) const { return !(*this == o); }
};

struct ChunkPosHash {
    size_t operator()(const ChunkPos& p) const {
        const uint64_t k = (uint64_t(uint32_t(p.x)) << 32) | uint32_t(p.z);
        return std::hash<uint64_t>{}(k);
    }
};

inline int chebyshev(ChunkPos a, ChunkPos b) {
    const int dx = a.x > b.x ? a.x - b.x : b.x - a.x;
    const int dz = a.z > b.z ? a.z - b.z : b.z - a.z;
    return dx > dz ? dx : dz;
}

class Chunk {
public:
    ChunkPos pos;

    static int index(int x, int y, int z) { return (y * CZ + z) * CX + x; }

    Block get(int x, int y, int z) const { return blocks_[index(x, y, z)]; }
    void set(int x, int y, int z, Block b) { blocks_[index(x, y, z)] = b; }

private:
    std::array<Block, CX * CY * CZ> blocks_{}; // all Air by default
};

} // namespace vox
