#pragma once
#include <array>
#include <cmath>

namespace mm {

struct Vec3 {
    float x = 0, y = 0, z = 0;
    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    constexpr Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator*(Vec3 o) const { return {x * o.x, y * o.y, z * o.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3& operator+=(Vec3 o) { x += o.x; y += o.y; z += o.z; return *this; }
};

constexpr float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec3 v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(Vec3 v) {
    const float l = length(v);
    return l > 0 ? v * (1.0f / l) : v;
}
constexpr Vec3 lerp3(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
};

/** Column-major 4x4 matrix (OpenGL convention): m[col * 4 + row]. */
struct Mat4 {
    std::array<float, 16> m{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    float& operator()(int row, int col) { return m[size_t(col * 4 + row)]; }
    float operator()(int row, int col) const { return m[size_t(col * 4 + row)]; }
    const float* data() const { return m.data(); }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int rr = 0; rr < 4; ++rr) {
                float s = 0;
                for (int k = 0; k < 4; ++k) s += (*this)(rr, k) * b(k, c);
                r(rr, c) = s;
            }
        return r;
    }
    Vec4 operator*(Vec4 v) const {
        return {(*this)(0, 0) * v.x + (*this)(0, 1) * v.y + (*this)(0, 2) * v.z + (*this)(0, 3) * v.w,
                (*this)(1, 0) * v.x + (*this)(1, 1) * v.y + (*this)(1, 2) * v.z + (*this)(1, 3) * v.w,
                (*this)(2, 0) * v.x + (*this)(2, 1) * v.y + (*this)(2, 2) * v.z + (*this)(2, 3) * v.w,
                (*this)(3, 0) * v.x + (*this)(3, 1) * v.y + (*this)(3, 2) * v.z + (*this)(3, 3) * v.w};
    }
    Vec3 transformPoint(Vec3 p) const {
        const Vec4 r = (*this) * Vec4{p.x, p.y, p.z, 1};
        return {r.x, r.y, r.z};
    }

    static Mat4 translate(Vec3 t) {
        Mat4 r;
        r(0, 3) = t.x;
        r(1, 3) = t.y;
        r(2, 3) = t.z;
        return r;
    }
    static Mat4 scale(Vec3 s) {
        Mat4 r;
        r(0, 0) = s.x;
        r(1, 1) = s.y;
        r(2, 2) = s.z;
        return r;
    }
    static Mat4 rotateX(float a) {
        Mat4 r;
        const float c = std::cos(a), s = std::sin(a);
        r(1, 1) = c; r(1, 2) = -s;
        r(2, 1) = s; r(2, 2) = c;
        return r;
    }
    static Mat4 rotateY(float a) {
        Mat4 r;
        const float c = std::cos(a), s = std::sin(a);
        r(0, 0) = c; r(0, 2) = s;
        r(2, 0) = -s; r(2, 2) = c;
        return r;
    }
    static Mat4 rotateZ(float a) {
        Mat4 r;
        const float c = std::cos(a), s = std::sin(a);
        r(0, 0) = c; r(0, 1) = -s;
        r(1, 0) = s; r(1, 1) = c;
        return r;
    }
    /** Right-handed perspective, depth to [-1, 1]. */
    static Mat4 perspective(float fovY, float aspect, float zNear, float zFar) {
        Mat4 r;
        const float f = 1.0f / std::tan(fovY / 2);
        r.m.fill(0);
        r(0, 0) = f / aspect;
        r(1, 1) = f;
        r(2, 2) = (zFar + zNear) / (zNear - zFar);
        r(2, 3) = 2 * zFar * zNear / (zNear - zFar);
        r(3, 2) = -1;
        return r;
    }
    static Mat4 ortho(float l, float r_, float b, float t, float n, float f) {
        Mat4 r;
        r(0, 0) = 2 / (r_ - l);
        r(1, 1) = 2 / (t - b);
        r(2, 2) = -2 / (f - n);
        r(0, 3) = -(r_ + l) / (r_ - l);
        r(1, 3) = -(t + b) / (t - b);
        r(2, 3) = -(f + n) / (f - n);
        return r;
    }
    static Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
        const Vec3 f = normalize(target - eye);
        const Vec3 s = normalize(cross(f, up));
        const Vec3 u = cross(s, f);
        Mat4 r;
        r(0, 0) = s.x; r(0, 1) = s.y; r(0, 2) = s.z;
        r(1, 0) = u.x; r(1, 1) = u.y; r(1, 2) = u.z;
        r(2, 0) = -f.x; r(2, 1) = -f.y; r(2, 2) = -f.z;
        r(0, 3) = -dot(s, eye);
        r(1, 3) = -dot(u, eye);
        r(2, 3) = dot(f, eye);
        return r;
    }
};

/** View frustum (6 planes, normals pointing inwards) for culling. */
struct Frustum {
    std::array<Vec4, 6> planes{};

    static Frustum fromMatrix(const Mat4& vp) {
        Frustum f;
        auto row = [&](int r) { return Vec4{vp(r, 0), vp(r, 1), vp(r, 2), vp(r, 3)}; };
        const Vec4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
        auto add = [](Vec4 a, Vec4 b, float s) { return Vec4{a.x + b.x * s, a.y + b.y * s, a.z + b.z * s, a.w + b.w * s}; };
        f.planes = {add(r3, r0, 1), add(r3, r0, -1), add(r3, r1, 1), add(r3, r1, -1), add(r3, r2, 1), add(r3, r2, -1)};
        for (Vec4& p : f.planes) {
            const float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
            p = {p.x / l, p.y / l, p.z / l, p.w / l};
        }
        return f;
    }

    bool aabbVisible(Vec3 lo, Vec3 hi) const {
        for (const Vec4& p : planes) {
            const Vec3 v{p.x >= 0 ? hi.x : lo.x, p.y >= 0 ? hi.y : lo.y, p.z >= 0 ? hi.z : lo.z};
            if (p.x * v.x + p.y * v.y + p.z * v.z + p.w < 0) return false;
        }
        return true;
    }
};

}  // namespace mm
