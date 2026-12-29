#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace mm {

constexpr float PI = 3.14159265358979f;

struct Vec2 {
    float x = 0, y = 0;
    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}
    constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
};
constexpr float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float length(Vec2 v) { return std::sqrt(dot(v, v)); }
inline Vec2 normalize(Vec2 v) {
    const float l = length(v);
    return l > 1e-12f ? v * (1.0f / l) : v;
}

struct Vec3 {
    float x = 0, y = 0, z = 0;
    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    constexpr Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator*(Vec3 o) const { return {x * o.x, y * o.y, z * o.z}; }
    constexpr Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3& operator+=(Vec3 o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(Vec3 o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};
constexpr float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec3 v) { return std::sqrt(dot(v, v)); }
/** sRGB colour to linear (gamma 2.2 approximation). */
inline Vec3 srgb(float r, float g, float b) { return {std::pow(r, 2.2f), std::pow(g, 2.2f), std::pow(b, 2.2f)}; }
inline Vec3 srgb(Vec3 c) { return srgb(c.x, c.y, c.z); }
inline Vec3 normalize(Vec3 v) {
    const float l = length(v);
    return l > 1e-12f ? v * (1.0f / l) : v;
}
constexpr Vec3 lerp3(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
    constexpr Vec3 xyz() const { return {x, y, z}; }
};

/** Unit quaternion rotation. */
struct Quat {
    float x = 0, y = 0, z = 0, w = 1;

    static Quat axisAngle(Vec3 axis, float angle) {
        const Vec3 a = normalize(axis) * std::sin(angle / 2);
        return {a.x, a.y, a.z, std::cos(angle / 2)};
    }
    static Quat euler(float pitchX, float yawY, float rollZ) {
        return axisAngle({0, 1, 0}, yawY) * axisAngle({1, 0, 0}, pitchX) * axisAngle({0, 0, 1}, rollZ);
    }
    Quat operator*(const Quat& b) const {
        return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
    }
    Vec3 rotate(Vec3 v) const {
        const Vec3 q{x, y, z};
        const Vec3 t = cross(q, v) * 2.f;
        return v + t * w + cross(q, t);
    }
    Quat conjugate() const { return {-x, -y, -z, w}; }
    static Quat slerp(Quat a, Quat b, float t) {
        float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
        if (d < 0) {
            b = {-b.x, -b.y, -b.z, -b.w};
            d = -d;
        }
        return towards(a, b, d, t);
    }

    static Quat slerpAsGiven(Quat a, Quat b, float t) { return towards(a, b, a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w, t); }

private:
    static Quat towards(Quat a, Quat b, float d, float t) {
        if (d > 0.9995f) {  // nlerp
            Quat r{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
            const float l = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
            return {r.x / l, r.y / l, r.z / l, r.w / l};
        }
        const float th = std::acos(d), s = std::sin(th);
        const float wa = std::sin((1 - t) * th) / s, wb = std::sin(t * th) / s;
        return {a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
    }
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
        Vec4 r;
        r.x = (*this)(0, 0) * v.x + (*this)(0, 1) * v.y + (*this)(0, 2) * v.z + (*this)(0, 3) * v.w;
        r.y = (*this)(1, 0) * v.x + (*this)(1, 1) * v.y + (*this)(1, 2) * v.z + (*this)(1, 3) * v.w;
        r.z = (*this)(2, 0) * v.x + (*this)(2, 1) * v.y + (*this)(2, 2) * v.z + (*this)(2, 3) * v.w;
        r.w = (*this)(3, 0) * v.x + (*this)(3, 1) * v.y + (*this)(3, 2) * v.z + (*this)(3, 3) * v.w;
        return r;
    }
    Vec3 transformPoint(Vec3 p) const {
        const Vec4 r = (*this) * Vec4{p.x, p.y, p.z, 1};
        return {r.x, r.y, r.z};
    }
    Vec3 transformDir(Vec3 d) const {
        const Vec4 r = (*this) * Vec4{d.x, d.y, d.z, 0};
        return {r.x, r.y, r.z};
    }
    Vec3 project(Vec3 p) const {
        const Vec4 r = (*this) * Vec4{p.x, p.y, p.z, 1};
        return {r.x / r.w, r.y / r.w, r.z / r.w};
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
    static Mat4 rotate(const Quat& q) {
        Mat4 r;
        const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z,
                    wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        r(0, 0) = 1 - 2 * (yy + zz); r(0, 1) = 2 * (xy - wz);     r(0, 2) = 2 * (xz + wy);
        r(1, 0) = 2 * (xy + wz);     r(1, 1) = 1 - 2 * (xx + zz); r(1, 2) = 2 * (yz - wx);
        r(2, 0) = 2 * (xz - wy);     r(2, 1) = 2 * (yz + wx);     r(2, 2) = 1 - 2 * (xx + yy);
        return r;
    }
    static Mat4 trs(Vec3 t, const Quat& q, Vec3 s) { return translate(t) * rotate(q) * scale(s); }

    /** Reverse-Z perspective with an infinite far plane, depth in [0,1] (glClipControl ZERO_TO_ONE).
        Near maps to 1, infinity to 0: float depth precision is spread evenly over the whole range. */
    static Mat4 perspectiveReverseZ(float fovY, float aspect, float zNear) {
        Mat4 r;
        r.m.fill(0);
        const float f = 1.0f / std::tan(fovY / 2);
        r(0, 0) = f / aspect;
        r(1, 1) = f;
        r(2, 3) = zNear;
        r(3, 2) = -1;
        return r;
    }
    /** Orthographic projection with depth in [0,1] (shadow maps). */
    static Mat4 orthoZO(float l, float rr, float b, float t, float n, float f) {
        Mat4 r;
        r(0, 0) = 2 / (rr - l);
        r(1, 1) = 2 / (t - b);
        r(2, 2) = -1 / (f - n);
        r(0, 3) = -(rr + l) / (rr - l);
        r(1, 3) = -(t + b) / (t - b);
        r(2, 3) = -n / (f - n);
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

    Mat4 inverse() const {
        const auto& a = m;
        std::array<float, 16> inv{};
        inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
        inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
        inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
        inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
        inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
        inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
        inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
        inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
        inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
        inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
        inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
        inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
        inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
        inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
        inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] - a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
        inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] + a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
        const float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
        Mat4 r;
        const float id = det != 0 ? 1.0f / det : 0.f;
        for (size_t i = 0; i < 16; ++i) r.m[i] = inv[i] * id;
        return r;
    }
};

/** View frustum planes (normals inwards), from a clip matrix with depth in [0,1]. */
struct Frustum {
    std::array<Vec4, 6> planes{};
    int count = 6;

    static Frustum fromMatrix(const Mat4& vp) {
        Frustum f;
        auto row = [&](int r) { return Vec4{vp(r, 0), vp(r, 1), vp(r, 2), vp(r, 3)}; };
        const Vec4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
        auto comb = [](Vec4 a, Vec4 b, float s) { return Vec4{a.x + b.x * s, a.y + b.y * s, a.z + b.z * s, a.w + b.w * s}; };
        // left, right, bottom, top, near (z <= w), far (z >= 0)
        const Vec4 p[6] = {comb(r3, r0, 1), comb(r3, r0, -1), comb(r3, r1, 1), comb(r3, r1, -1), comb(r3, r2, -1), r2};
        f.count = 0;
        for (const Vec4& pl : p) {
            const float l = std::sqrt(pl.x * pl.x + pl.y * pl.y + pl.z * pl.z);
            if (l < 1e-6f) continue;  // infinite far plane of a reverse-Z projection
            f.planes[size_t(f.count++)] = {pl.x / l, pl.y / l, pl.z / l, pl.w / l};
        }
        return f;
    }

    bool sphereVisible(Vec3 c, float r) const {
        for (int i = 0; i < count; ++i) {
            const Vec4& p = planes[size_t(i)];
            if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) return false;
        }
        return true;
    }

    bool aabbVisible(Vec3 lo, Vec3 hi) const {
        for (int i = 0; i < count; ++i) {
            const Vec4& p = planes[size_t(i)];
            const Vec3 v{p.x >= 0 ? hi.x : lo.x, p.y >= 0 ? hi.y : lo.y, p.z >= 0 ? hi.z : lo.z};
            if (p.x * v.x + p.y * v.y + p.z * v.z + p.w < 0) return false;
        }
        return true;
    }
};

}  // namespace mm
