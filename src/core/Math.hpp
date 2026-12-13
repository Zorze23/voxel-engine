#pragma once
// Small, dependency-free 3D math: vectors, 4x4 matrices (column-major, OpenGL
// convention) and view-frustum culling.
#include <cmath>

namespace vox {

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
};

inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(const Vec3& v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(const Vec3& v) {
    float l = length(v);
    return l > 0.0f ? v * (1.0f / l) : v;
}

// Column-major: element (row, col) lives at m[col * 4 + row].
struct Mat4 {
    float m[16];
    static Mat4 identity() {
        Mat4 r{};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }
};

inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + row] * b.m[col * 4 + k];
            r.m[col * 4 + row] = s;
        }
    return r;
}

inline Mat4 perspective(float fovyRadians, float aspect, float zNear, float zFar) {
    const float t = 1.0f / std::tan(fovyRadians * 0.5f);
    Mat4 r{};
    r.m[0] = t / aspect;
    r.m[5] = t;
    r.m[10] = (zFar + zNear) / (zNear - zFar);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
    return r;
}

inline Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
    const Vec3 f = normalize(center - eye);
    const Vec3 s = normalize(cross(f, up));
    const Vec3 u = cross(s, f);
    Mat4 r = Mat4::identity();
    r.m[0] = s.x;  r.m[4] = s.y;  r.m[8] = s.z;
    r.m[1] = u.x;  r.m[5] = u.y;  r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -dot(s, eye);
    r.m[13] = -dot(u, eye);
    r.m[14] = dot(f, eye);
    return r;
}

// Six clip planes extracted from a view-projection matrix (Gribb/Hartmann).
// Used to skip drawing chunks that are outside the camera's view.
struct Frustum {
    float planes[6][4];

    static Frustum fromMatrix(const Mat4& vp) {
        auto row = [&](int i, float out[4]) {
            out[0] = vp.m[i]; out[1] = vp.m[4 + i]; out[2] = vp.m[8 + i]; out[3] = vp.m[12 + i];
        };
        float r0[4], r1[4], r2[4], r3[4];
        row(0, r0); row(1, r1); row(2, r2); row(3, r3);
        Frustum f{};
        for (int k = 0; k < 4; ++k) {
            f.planes[0][k] = r3[k] + r0[k]; // left
            f.planes[1][k] = r3[k] - r0[k]; // right
            f.planes[2][k] = r3[k] + r1[k]; // bottom
            f.planes[3][k] = r3[k] - r1[k]; // top
            f.planes[4][k] = r3[k] + r2[k]; // near
            f.planes[5][k] = r3[k] - r2[k]; // far
        }
        return f;
    }

    // True if the axis-aligned box [mn, mx] is at least partly inside.
    bool intersectsAabb(const Vec3& mn, const Vec3& mx) const {
        for (const auto& p : planes) {
            const float x = p[0] >= 0 ? mx.x : mn.x;
            const float y = p[1] >= 0 ? mx.y : mn.y;
            const float z = p[2] >= 0 ? mx.z : mn.z;
            if (p[0] * x + p[1] * y + p[2] * z + p[3] < 0.0f) return false;
        }
        return true;
    }
};

} // namespace vox
