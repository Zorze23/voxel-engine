#pragma once
#include <cstdint>

namespace vox {

enum class Block : uint8_t { Air = 0, Grass, Dirt, Stone, Sand, Snow, Wood, Leaves, Count };

inline bool isSolid(Block b) { return b != Block::Air; }

struct Color { float r, g, b; };

// Face index: 0 +X, 1 -X, 2 +Y (top), 3 -Y (bottom), 4 +Z, 5 -Z
inline Color blockColor(Block b, int face) {
    switch (b) {
        case Block::Grass:
            if (face == 2) return {0.36f, 0.66f, 0.28f};
            if (face == 3) return {0.55f, 0.40f, 0.26f};
            return {0.47f, 0.45f, 0.25f};
        case Block::Dirt:   return {0.55f, 0.40f, 0.26f};
        case Block::Stone:  return {0.50f, 0.50f, 0.53f};
        case Block::Sand:   return {0.86f, 0.80f, 0.55f};
        case Block::Snow:   return {0.95f, 0.96f, 0.98f};
        case Block::Wood:   return {0.45f, 0.32f, 0.18f};
        case Block::Leaves: return {0.22f, 0.50f, 0.20f};
        default:            return {1.0f, 0.0f, 1.0f}; // magenta = bug
    }
}

inline const char* blockName(Block b) {
    switch (b) {
        case Block::Grass: return "Grass";
        case Block::Dirt: return "Dirt";
        case Block::Stone: return "Stone";
        case Block::Sand: return "Sand";
        case Block::Snow: return "Snow";
        case Block::Wood: return "Wood";
        case Block::Leaves: return "Leaves";
        default: return "Air";
    }
}

} // namespace vox
