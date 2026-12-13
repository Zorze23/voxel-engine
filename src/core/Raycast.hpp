#pragma once
#include "core/Math.hpp"

#include <functional>
#include <optional>

namespace vox {

struct RayHit {
    int x, y, z;          // the solid block that was hit
    int prevX, prevY, prevZ; // the empty cell just before it (where a new block goes)
    float distance;
};

// Voxel traversal (Amanatides & Woo DDA): steps through every grid cell the ray
// touches, in order, until it finds a solid one or exceeds maxDistance.
std::optional<RayHit> raycastVoxels(const Vec3& origin, const Vec3& direction, float maxDistance,
                                    const std::function<bool(int, int, int)>& isSolidAt);

} // namespace vox
