#include "core/Raycast.hpp"

#include <cmath>
#include <limits>

namespace vox {

std::optional<RayHit> raycastVoxels(const Vec3& origin, const Vec3& direction, float maxDistance,
                                    const std::function<bool(int, int, int)>& isSolidAt) {
    const Vec3 dir = normalize(direction);
    const float inf = std::numeric_limits<float>::infinity();

    int cell[3] = {int(std::floor(origin.x)), int(std::floor(origin.y)), int(std::floor(origin.z))};
    const float o[3] = {origin.x, origin.y, origin.z};
    const float d[3] = {dir.x, dir.y, dir.z};

    int step[3];
    float tMax[3], tDelta[3];
    for (int i = 0; i < 3; ++i) {
        if (d[i] > 0) {
            step[i] = 1;
            tDelta[i] = 1.0f / d[i];
            tMax[i] = (float(cell[i] + 1) - o[i]) * tDelta[i];
        } else if (d[i] < 0) {
            step[i] = -1;
            tDelta[i] = -1.0f / d[i];
            tMax[i] = (o[i] - float(cell[i])) * tDelta[i];
        } else {
            step[i] = 0;
            tDelta[i] = inf;
            tMax[i] = inf;
        }
    }

    int prev[3] = {cell[0], cell[1], cell[2]};
    float t = 0.0f;
    while (t <= maxDistance) {
        if (isSolidAt(cell[0], cell[1], cell[2]))
            return RayHit{cell[0], cell[1], cell[2], prev[0], prev[1], prev[2], t};

        prev[0] = cell[0]; prev[1] = cell[1]; prev[2] = cell[2];
        int axis = 0;
        if (tMax[1] < tMax[axis]) axis = 1;
        if (tMax[2] < tMax[axis]) axis = 2;
        t = tMax[axis];
        cell[axis] += step[axis];
        tMax[axis] += tDelta[axis];
    }
    return std::nullopt;
}

} // namespace vox
