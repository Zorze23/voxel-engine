#pragma once
#include "core/Chunk.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace vox {

// A chunk plus its 8 neighbours. The mesher needs neighbours to decide whether
// a face on the chunk border is hidden, and for ambient occlusion at corners.
// Holding shared_ptr<const Chunk> means a worker thread can mesh safely while
// the main thread keeps editing: edits create a new chunk (copy-on-write).
struct Neighborhood {
    std::shared_ptr<const Chunk> chunks[3][3]; // [dx + 1][dz + 1], center = [1][1]

    // Local coordinates relative to the center chunk; x/z may be -1..16.
    Block get(int x, int y, int z) const {
        if (y < 0) return Block::Stone; // treat below-world as solid: no bottom faces
        if (y >= CY) return Block::Air;
        const int cx = x < 0 ? 0 : (x >= CX ? 2 : 1);
        const int cz = z < 0 ? 0 : (z >= CZ ? 2 : 1);
        const Chunk* c = chunks[cx][cz].get();
        if (!c) return Block::Air;
        return c->get(x - (cx - 1) * CX, y, z - (cz - 1) * CZ);
    }
};

// Interleaved vertex: position (x, y, z) then color (r, g, b) = 6 floats.
constexpr int kFloatsPerVertex = 6;

struct MeshData {
    std::vector<float> vertices;
    std::vector<uint32_t> indices;
    size_t faces = 0;        // faces actually emitted
    size_t solidBlocks = 0;  // naive approach would emit solidBlocks * 6 faces
    size_t naiveFaces() const { return solidBlocks * 6; }
};

// Builds the render mesh for the center chunk of `n`:
//  - hidden-face culling (faces touching another solid block are skipped)
//  - per-vertex ambient occlusion with anisotropy-correcting quad flipping
//  - directional face shading + subtle per-block color variation
MeshData meshChunk(const Neighborhood& n);

} // namespace vox
