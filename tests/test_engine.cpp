#include <atomic>

#include "engine/anim/skeleton.hpp"
#include "engine/core/jobs.hpp"
#include "engine/core/vecmath.hpp"
#include "engine/render/texgen.hpp"
#include "engine/terrain/heightfield.hpp"
#include "tests/test.hpp"

using namespace mm;

TEST("Reverse-Z: nah -> 1, unendlich -> 0, Frustum ohne Far-Plane") {
    const Mat4 p = Mat4::perspectiveReverseZ(1.0f, 16.f / 9, 0.1f);
    CHECK_NEAR(p.project({0, 0, -0.1f}).z, 1.0, 1e-5);
    CHECK(p.project({0, 0, -1000.0f}).z < 1e-3f);
    CHECK(p.project({0, 0, -1000.0f}).z > 0.0f);
    const Mat4 vp = p * Mat4::lookAt({0, 0, 0}, {0, 0, -1}, {0, 1, 0});
    const Frustum f = Frustum::fromMatrix(vp);
    CHECK_EQ(f.count, 5);  // the infinite far plane is dropped
    CHECK(f.sphereVisible({0, 0, -5000}, 1));
    CHECK(!f.sphereVisible({0, 0, 5}, 1));
    CHECK(!f.sphereVisible({-500, 0, -10}, 1));
}

TEST("Mat4: Inverse und Quaternion-Rotation") {
    const Mat4 m = Mat4::trs({1, 2, 3}, Quat::euler(0.3f, 1.1f, -0.4f), {2, 2, 2});
    const Mat4 id = m * m.inverse();
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) CHECK_NEAR(id(r, c), r == c ? 1.0 : 0.0, 1e-4);
    const Quat q = Quat::axisAngle({0, 1, 0}, PI / 2);
    const Vec3 v = q.rotate({1, 0, 0});
    CHECK_NEAR(v.x, 0, 1e-5);
    CHECK_NEAR(v.z, -1, 1e-5);
    const Vec3 w = Mat4::rotate(q).transformDir({1, 0, 0});
    CHECK_NEAR(w.z, -1, 1e-5);
}

TEST("Job-System: parallelFor deckt jeden Index genau einmal ab") {
    JobSystem jobs(3);
    std::vector<std::atomic<int>> hits(10000);
    jobs.parallelFor(10000, 37, [&](int b, int e) {
        for (int i = b; i < e; ++i) hits[size_t(i)]++;
    });
    for (auto& h : hits) CHECK_EQ(h.load(), 1);
    // nested parallelism must not deadlock
    std::atomic<int> sum{0};
    jobs.parallelFor(8, 1, [&](int, int) { jobs.parallelFor(8, 1, [&](int, int) { sum++; }); });
    CHECK_EQ(sum.load(), 64);
}

TEST("Heightfield: deterministisch, stetig, abwechslungsreich") {
    Heightfield a, b, c;
    a.seed = b.seed = 7;
    c.seed = 8;
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 2000; ++i) {
        const float x = float(i) * 13.7f - 9000, z = float(i % 97) * 41.3f - 2000;
        const float h = a.height(x, z);
        CHECK_EQ(h, b.height(x, z));
        CHECK(std::abs(a.height(x + 0.05f, z) - h) < 0.6f);  // no jumps
        lo = std::min(lo, h);
        hi = std::max(hi, h);
    }
    CHECK(hi - lo > 80);  // hills and valleys
    CHECK(lo < 0);        // some water
    CHECK(a.height(100, 200) != c.height(100, 200));
    const Vec3 n = a.normal(10, 10);
    CHECK_NEAR(length(n), 1.0, 1e-4);
    CHECK(n.y > 0);
    const float f = a.forest(123, 456);
    CHECK(f >= 0 && f <= 1);
}

TEST("Two-Bone-IK erreicht erreichbare Ziele exakt") {
    const float l1 = 0.44f, l2 = 0.43f;
    for (Vec2 t : {Vec2{0.1f, 0.7f}, Vec2{-0.2f, 0.6f}, Vec2{0.3f, 0.5f}, Vec2{0.0f, 0.86f}}) {
        float hip, knee;
        twoBoneIK(l1, l2, t, hip, knee);
        // forward kinematics in the same convention: angle from straight down, forward positive
        const Vec2 kneeP{std::sin(hip) * l1, std::cos(hip) * l1};
        const float a2 = hip - knee;
        const Vec2 foot{kneeP.x + std::sin(a2) * l2, kneeP.y + std::cos(a2) * l2};
        CHECK_NEAR(foot.x, t.x, 1e-3);
        CHECK_NEAR(foot.y, t.y, 1e-3);
        CHECK(knee >= 0);  // knees never bend the wrong way
    }
}

TEST("Skelett: Vorwaertskinematik verkettet Gelenke") {
    Skeleton s;
    const int a = s.add("a", -1, {0, 1, 0});
    const int b = s.add("b", a, {0, -0.5f, 0});
    Pose p(s.size());
    p.rotation[size_t(a)] = Quat::axisAngle({0, 0, 1}, PI / 2);
    std::vector<Mat4> w;
    computeWorld(s, p, Mat4{}, w);
    const Vec3 pb = w[size_t(b)].transformPoint({0, 0, 0});
    CHECK_NEAR(pb.x, 0.5, 1e-5);
    CHECK_NEAR(pb.y, 1.0, 1e-5);
}

TEST("Textursynthese: kachelbar und parallel deterministisch") {
    JobSystem jobs(2);
    auto recipe = [](float u, float v, const TexNoise& n) {
        MaterialSample s;
        s.height = n.fbm(u, v, 4, 4);
        s.r = s.g = s.b = s.height;
        return s;
    };
    const MaterialPixels a = synthesizeMaterial(jobs, 64, 9, recipe, 4);
    const MaterialPixels b = synthesizeMaterial(jobs, 64, 9, recipe, 4);
    CHECK(a.albedo == b.albedo);
    // periodic noise: the left and right border columns are continuous
    TexNoise n{3};
    CHECK_NEAR(n.fbm(0.0f, 0.3f, 4, 4), n.fbm(1.0f, 0.3f, 4, 4), 1e-4);
}
