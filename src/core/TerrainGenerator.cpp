#include "core/TerrainGenerator.hpp"

#include <algorithm>
#include <cmath>

namespace vox {

TerrainGenerator::TerrainGenerator(uint32_t seed) : seed_(seed), noise_(seed) {}

int TerrainGenerator::heightAt(int wx, int wz) const {
    const float x = float(wx), z = float(wz);
    // Three noise layers: broad continents, rolling hills, and ridged mountains.
    const float continents = noise_.fbm2(x * 0.004f, z * 0.004f, 4);
    const float hills = noise_.fbm2(x * 0.02f + 137.0f, z * 0.02f + 137.0f, 4);
    float mountains = noise_.fbm2(x * 0.008f - 311.0f, z * 0.008f - 311.0f, 3);
    mountains = std::max(0.0f, mountains);

    const float h = 48.0f + continents * 22.0f + hills * 6.0f + mountains * mountains * 140.0f;
    return std::clamp(int(h), 4, CY - 12);
}

void TerrainGenerator::generate(Chunk& chunk) const {
    const int ox = chunk.pos.x * CX;
    const int oz = chunk.pos.z * CZ;

    for (int lz = 0; lz < CZ; ++lz) {
        for (int lx = 0; lx < CX; ++lx) {
            const int h = heightAt(ox + lx, oz + lz);
            const bool beach = h <= kSandLevel;
            const bool peak = h >= kSnowLevel;

            for (int y = 0; y <= h; ++y) {
                Block b;
                if (y == h)          b = beach ? Block::Sand : (peak ? Block::Snow : Block::Grass);
                else if (y > h - 4)  b = beach ? Block::Sand : (peak ? Block::Stone : Block::Dirt);
                else                 b = Block::Stone;
                chunk.set(lx, y, lz, b);
            }

            // ~1% of grass columns get a tree. Kept 2 blocks from the chunk edge so
            // the leaves never cross into a neighbouring chunk.
            const uint32_t r = hash2(ox + lx, oz + lz, seed_);
            const bool inBounds = lx >= 2 && lx < CX - 2 && lz >= 2 && lz < CZ - 2;
            if (inBounds && !beach && !peak && (r % 97u) == 0u) placeTree(chunk, lx, h, lz, r);
        }
    }
}

void TerrainGenerator::placeTree(Chunk& chunk, int lx, int ground, int lz, uint32_t h) const {
    const int trunk = 4 + int((h >> 8) % 2u);
    const int top = ground + trunk;
    if (top + 2 >= CY) return;

    for (int y = ground + 1; y <= top; ++y) chunk.set(lx, y, lz, Block::Wood);

    for (int y = top - 1; y <= top + 2; ++y) {
        const int r = (y >= top + 1) ? 1 : 2;
        for (int dz = -r; dz <= r; ++dz)
            for (int dx = -r; dx <= r; ++dx) {
                // Trim some corners so trees look less like cubes.
                const bool corner = (dx == -r || dx == r) && (dz == -r || dz == r);
                if (corner && (hash3(lx + dx, y, lz + dz) & 1u)) continue;
                if (dx == 0 && dz == 0 && y <= top) continue; // trunk
                if (chunk.get(lx + dx, y, lz + dz) == Block::Air)
                    chunk.set(lx + dx, y, lz + dz, Block::Leaves);
            }
    }
}

} // namespace vox
