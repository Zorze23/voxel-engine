#include "core/Mesher.hpp"
#include "core/Noise.hpp"

namespace vox {

namespace {

struct FaceDef {
    int axis;    // 0 = x, 1 = y, 2 = z
    int sign;    // +1 or -1
    float shade; // fake directional lighting
};

// Same order as blockColor(): +X, -X, +Y, -Y, +Z, -Z
constexpr FaceDef kFaces[6] = {
    {0, +1, 0.80f}, {0, -1, 0.80f},
    {1, +1, 1.00f}, {1, -1, 0.50f},
    {2, +1, 0.68f}, {2, -1, 0.68f},
};

// Ambient occlusion level 0 (fully occluded) .. 3 (open) -> brightness.
constexpr float kAoCurve[4] = {0.50f, 0.68f, 0.84f, 1.00f};

// Quad corners in (u, v) face space. For +sign faces this order is
// counter-clockwise seen from outside; for -sign faces we reverse it.
constexpr int kCornersPos[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
constexpr int kCornersNeg[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};

} // namespace

MeshData meshChunk(const Neighborhood& n) {
    MeshData out;
    const Chunk& c = *n.chunks[1][1];
    const int ox = c.pos.x * CX;
    const int oz = c.pos.z * CZ;

    auto solidAt = [&](const int p[3]) { return isSolid(n.get(p[0], p[1], p[2])) ? 1 : 0; };

    for (int y = 0; y < CY; ++y)
        for (int z = 0; z < CZ; ++z)
            for (int x = 0; x < CX; ++x) {
                const Block b = c.get(x, y, z);
                if (!isSolid(b)) continue;
                ++out.solidBlocks;

                const int p[3] = {x, y, z};
                // Tiny per-block brightness jitter so flat areas don't look plastic.
                const float jitter = 0.93f + float(hash3(ox + x, y, oz + z) & 255u) / 255.0f * 0.07f;

                for (int f = 0; f < 6; ++f) {
                    const FaceDef& F = kFaces[f];
                    const int d = F.axis, u = (d + 1) % 3, v = (d + 2) % 3;

                    // Neighbour on the other side of this face.
                    int q[3] = {x, y, z};
                    q[d] += F.sign;
                    if (solidAt(q)) continue; // hidden face: skip it

                    const auto& corners = F.sign > 0 ? kCornersPos : kCornersNeg;
                    const Color col = blockColor(b, f);
                    const uint32_t base = uint32_t(out.vertices.size() / kFloatsPerVertex);
                    int ao[4];

                    for (int i = 0; i < 4; ++i) {
                        const int a = corners[i][0], bb = corners[i][1];

                        // AO: look at the two edge neighbours and the corner neighbour
                        // in the layer in front of the face.
                        int s1[3] = {q[0], q[1], q[2]};
                        int s2[3] = {q[0], q[1], q[2]};
                        int cn[3] = {q[0], q[1], q[2]};
                        s1[u] += a ? 1 : -1;
                        s2[v] += bb ? 1 : -1;
                        cn[u] += a ? 1 : -1;
                        cn[v] += bb ? 1 : -1;
                        const int side1 = solidAt(s1), side2 = solidAt(s2), corner = solidAt(cn);
                        ao[i] = (side1 && side2) ? 0 : 3 - (side1 + side2 + corner);

                        float vp[3];
                        vp[d] = float(p[d] + (F.sign > 0 ? 1 : 0));
                        vp[u] = float(p[u] + a);
                        vp[v] = float(p[v] + bb);

                        const float k = F.shade * kAoCurve[ao[i]] * jitter;
                        out.vertices.insert(out.vertices.end(),
                                            {vp[0] + float(ox), vp[1], vp[2] + float(oz),
                                             col.r * k, col.g * k, col.b * k});
                    }

                    // Pick the quad diagonal that interpolates AO smoothly.
                    if (ao[0] + ao[2] > ao[1] + ao[3])
                        out.indices.insert(out.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
                    else
                        out.indices.insert(out.indices.end(), {base + 1, base + 2, base + 3, base + 1, base + 3, base});
                    ++out.faces;
                }
            }
    return out;
}

} // namespace vox
