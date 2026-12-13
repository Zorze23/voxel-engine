#include "core/Noise.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>

namespace vox {

namespace {
float fade(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }
float lerp(float a, float b, float t) { return a + t * (b - a); }

// One of 8 gradient directions, chosen by the hash.
float grad(int hash, float x, float y) {
    switch (hash & 7) {
        case 0: return  x + y;
        case 1: return -x + y;
        case 2: return  x - y;
        case 3: return -x - y;
        case 4: return  x;
        case 5: return -x;
        case 6: return  y;
        default: return -y;
    }
}
} // namespace

Perlin::Perlin(uint32_t seed) {
    std::array<uint8_t, 256> p{};
    std::iota(p.begin(), p.end(), 0);
    std::mt19937 rng(seed);
    std::shuffle(p.begin(), p.end(), rng);
    for (int i = 0; i < 512; ++i) perm_[i] = p[i & 255];
}

float Perlin::noise2(float x, float y) const {
    const float fx = std::floor(x), fy = std::floor(y);
    const int X = int(fx) & 255, Y = int(fy) & 255;
    const float xf = x - fx, yf = y - fy;
    const float u = fade(xf), v = fade(yf);

    const int aa = perm_[perm_[X] + Y];
    const int ab = perm_[perm_[X] + Y + 1];
    const int ba = perm_[perm_[X + 1] + Y];
    const int bb = perm_[perm_[X + 1] + Y + 1];

    const float x1 = lerp(grad(aa, xf, yf), grad(ba, xf - 1.0f, yf), u);
    const float x2 = lerp(grad(ab, xf, yf - 1.0f), grad(bb, xf - 1.0f, yf - 1.0f), u);
    return lerp(x1, x2, v) * 0.7071f; // scale diagonal gradients into ~[-1, 1]
}

float Perlin::fbm2(float x, float y, int octaves, float lacunarity, float gain) const {
    float sum = 0.0f, amp = 1.0f, freq = 1.0f, norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * noise2(x * freq, y * freq);
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return sum / norm;
}

} // namespace vox
