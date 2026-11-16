#include "game/sim/dungeon.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float WALL_T = 0.9f;      // wall thickness (walls stand just outside the room rectangle)
constexpr float CORRIDOR_W = 5.0f;  // corridor width = doorway width
const char* NAMES[] = {"Hrafnsholm", "Ylvergard", "Skarnheim", "Draumvik"};

enum Dir { PZ = 0, PX = 1, NX = 2 };

/** Rectangle of length `len` and width `w` leaving room `from` through the middle of its `d` edge. */
Rect extend(const Rect& from, Dir d, float len, float w) {
    const Vec2 c = from.center();
    switch (d) {
        case PZ: return {c.x - w / 2, from.z1, c.x + w / 2, from.z1 + len};
        case PX: return {from.x1, c.y - w / 2, from.x1 + len, c.y + w / 2};
        case NX: return {from.x0 - len, c.y - w / 2, from.x0, c.y + w / 2};
    }
    return from;
}

/** Overlap of [a0,a1] and [b0,b1], or an empty interval. */
bool overlap1(float a0, float a1, float b0, float b1, float& o0, float& o1) {
    o0 = std::max(a0, b0);
    o1 = std::min(a1, b1);
    return o1 - o0 > 0.5f;
}

struct Gap {
    float a, b;
};

/** Doorways on the edge of room `i`: intervals where another room touches that edge. */
std::vector<Gap> edgeGaps(const std::vector<Room>& rooms, size_t i, int edge) {
    std::vector<Gap> gaps;
    const Rect& r = rooms[i].r;
    for (size_t j = 0; j < rooms.size(); ++j) {
        if (j == i) continue;
        const Rect& o = rooms[j].r;
        float g0, g1;
        constexpr float E = 0.01f;
        switch (edge) {
            case 0: if (std::abs(o.z1 - r.z0) < E && overlap1(r.x0, r.x1, o.x0, o.x1, g0, g1)) gaps.push_back({g0, g1}); break;  // -z
            case 1: if (std::abs(o.z0 - r.z1) < E && overlap1(r.x0, r.x1, o.x0, o.x1, g0, g1)) gaps.push_back({g0, g1}); break;  // +z
            case 2: if (std::abs(o.x1 - r.x0) < E && overlap1(r.z0, r.z1, o.z0, o.z1, g0, g1)) gaps.push_back({g0, g1}); break;  // -x
            case 3: if (std::abs(o.x0 - r.x1) < E && overlap1(r.z0, r.z1, o.z0, o.z1, g0, g1)) gaps.push_back({g0, g1}); break;  // +x
        }
    }
    return gaps;
}

}  // namespace

bool DungeonLayout::walkable(float x, float z, float margin) const {
    // a point near a doorway may lie in two touching rooms; inside either one is enough
    for (const Room& r : rooms)
        if (r.r.contains(x, z, -0.01f)) {
            if (margin <= 0) return true;
            // margin only applies against walls, not across doorways into the neighbouring room
            bool ok = true;
            for (int k = 0; k < 4 && ok; ++k) {
                const float px = k == 0 ? x - margin : k == 1 ? x + margin : x, pz = k == 2 ? z - margin : k == 3 ? z + margin : z;
                bool inside = false;
                for (const Room& o : rooms) inside = inside || o.r.contains(px, pz, -0.01f);
                ok = inside;
            }
            if (ok) return true;
        }
    return false;
}

bool DungeonLayout::onPlatform(float x, float z) const {
    for (const Room& r : rooms)
        if (r.r.contains(x, z, -WALL_T - 0.1f)) return true;
    return false;
}

void DungeonLayout::colliders(float x, float z, float radius, std::vector<Collider>& out) const {
    if (!bounds.contains(x, z, -radius)) return;
    for (const Prop& p : props) {
        if (p.kind != PropKind::Pillar && p.kind != PropKind::RuneStone && p.kind != PropKind::Brazier && p.kind != PropKind::Broken) continue;
        const float r = std::max(p.size.x, p.size.z) * 0.5f;
        const float dx = p.pos.x - x, dz = p.pos.z - z;
        if (dx * dx + dz * dz < (r + radius) * (r + radius)) out.push_back({p.pos.x, p.pos.z, r});
    }
}

DungeonLayout generateDungeon(const Heightfield& hf, Vec2 near, uint32_t seed) {
    Rng rng(seed ^ 0xd0d6e0u);
    DungeonLayout d;
    d.name = std::string("Ruinen von ") + NAMES[seed % 4];

    // ---------------------------------------------------------------- rooms (local space, chain towards +z)
    std::vector<Room>& rooms = d.rooms;
    rooms.push_back({{-9, -7, 9, 7}, RoomKind::Entrance});
    size_t cur = 0;
    const int chambers = rng.intRange(3, 4);
    auto place = [&](float roomW, float roomD, RoomKind kind) {
        Dir order[3] = {PZ, PX, NX};
        if (rng.chance(0.55)) std::swap(order[0], order[rng.chance(0.5) ? 1 : 2]);  // turn sometimes
        for (Dir dir : order) {
            const float len = float(rng.range(8, 13));
            const Rect corr = extend(rooms[cur].r, dir, len, CORRIDOR_W);
            Rect room = extend(corr, dir, dir == PZ ? roomD : roomW, dir == PZ ? roomW : roomD);
            bool ok = true;
            for (size_t i = 0; i < rooms.size() && ok; ++i) {
                if (i != cur && rooms[i].r.overlaps(corr, 2.0f)) ok = false;
                if (rooms[i].r.overlaps(room, 4.0f)) ok = false;
            }
            if (!ok) continue;
            rooms.push_back({corr, RoomKind::Corridor});
            rooms.push_back({room, kind});
            cur = rooms.size() - 1;
            return true;
        }
        return false;
    };
    for (int i = 0; i < chambers; ++i) place(float(rng.range(16, 24)), float(rng.range(16, 24)), RoomKind::Chamber);
    if (!place(32, 32, RoomKind::BossArena)) {  // cannot fail in practice (+z is always free), keep a fallback
        const Rect corr = extend(rooms[cur].r, PZ, 10, CORRIDOR_W);
        rooms.push_back({corr, RoomKind::Corridor});
        rooms.push_back({extend(corr, PZ, 32, 32), RoomKind::BossArena});
    }

    Rect local = rooms[0].r;
    for (const Room& r : rooms)
        local = {std::min(local.x0, r.r.x0), std::min(local.z0, r.r.z0), std::max(local.x1, r.r.x1), std::max(local.z1, r.r.z1)};
    const float stairsDepth = 4.0f, portalGap = 5.0f;
    local.z0 -= stairsDepth + portalGap + 4.0f;  // stairs and portal in front of the entrance
    local = {local.x0 - 2, local.z0, local.x1 + 2, local.z1 + 2};

    // ---------------------------------------------------------------- anchor: flattest dry spot
    Vec2 best = near;
    float bestScore = 1e9f, bestMax = 0, bestMin = 0;
    for (float r = 120; r <= 450; r += 30)
        for (int k = 0; k < 24; ++k) {
            const float a = float(k) / 24.0f * 2 * PI + r * 0.01f;
            const Vec2 c{near.x + std::cos(a) * r, near.y + std::sin(a) * r};
            float lo = 1e9f, hi = -1e9f;
            bool wet = false;
            for (float z = local.z0; z <= local.z1 && !wet; z += 4)
                for (float x = local.x0; x <= local.x1; x += 4) {
                    const float h = hf.height(c.x + x, c.y + z, 6);
                    lo = std::min(lo, h);
                    hi = std::max(hi, h);
                    if (h < 2.5f || hf.plateauMask(c.x + x, c.y + z) > 0.0f) {  // CITY: not on the district's plateau
                        wet = true;
                        break;
                    }
                }
            if (wet) continue;
            const float score = (hi - lo) + r * 0.004f + std::max(0.0f, hf.forest(c.x, c.y) - 0.5f) * 4;
            if (score < bestScore) bestScore = score, best = c, bestMax = hi, bestMin = lo;
        }
    d.floorY = bestMax + 1.0f;  // clear of grass blades growing on the terrain below
    const float bottom = bestMin - 1.5f;
    auto W = [&](Rect r) { return Rect{r.x0 + best.x, r.z0 + best.y, r.x1 + best.x, r.z1 + best.y}; };
    for (Room& r : rooms) r.r = W(r.r);
    d.bounds = W(local);

    // ---------------------------------------------------------------- props
    auto prop = [&](PropKind k, float x, float y, float z, Vec3 size, float yaw = 0) {
        d.props.push_back({k, {x, y, z}, size, yaw, rng.nextU32()});
    };
    const float fy = d.floorY;
    for (size_t i = 0; i < rooms.size(); ++i) {
        const Rect& r = rooms[i].r;
        const Vec2 c = r.center();
        prop(PropKind::Plinth, c.x, bottom, c.y, {r.width() + 2 * WALL_T, fy - bottom, r.depth() + 2 * WALL_T});
        // ruined walls along every edge, with doorways where rooms connect
        for (int e = 0; e < 4; ++e) {
            const bool alongX = e < 2;
            const float a0 = alongX ? r.x0 - WALL_T : r.z0 - WALL_T, a1 = alongX ? r.x1 + WALL_T : r.z1 + WALL_T;
            const float line = e == 0 ? r.z0 - WALL_T / 2 : e == 1 ? r.z1 + WALL_T / 2 : e == 2 ? r.x0 - WALL_T / 2 : r.x1 + WALL_T / 2;
            std::vector<Gap> gaps = edgeGaps(rooms, i, e);
            if (i == 0 && e == 0) gaps.push_back({c.x - CORRIDOR_W / 2, c.x + CORRIDOR_W / 2});  // main entrance
            float t = a0;
            while (t < a1 - 0.3f) {
                float len = float(rng.range(2.2, 3.4));
                float end = std::min(a1, t + len);
                for (const Gap& g : gaps)  // stop at a doorway, continue behind it
                    if (t < g.b && end > g.a) {
                        if (t >= g.a - 0.01f) {
                            t = g.b;
                            end = t;
                        } else {
                            end = g.a;
                        }
                    }
                if (end - t > 0.3f) {
                    const float mid = (t + end) * 0.5f;
                    const bool corridor = rooms[i].kind == RoomKind::Corridor;
                    const float h = corridor ? float(rng.range(1.0, 2.6)) : (rng.chance(0.2) ? float(rng.range(0.9, 1.6)) : float(rng.range(2.6, 4.8)));
                    if (alongX) prop(PropKind::Wall, mid, fy, line, {end - t - 0.06f, h, WALL_T});
                    else prop(PropKind::Wall, line, fy, mid, {WALL_T, h, end - t - 0.06f});
                }
                t = std::max(t, end);
            }
        }
        if (rooms[i].kind == RoomKind::Corridor) continue;
        // columns in the corners and along the long walls of halls
        const float in = 1.3f;
        for (int k = 0; k < 4; ++k) {
            const float x = k & 1 ? r.x1 - in : r.x0 + in, z = k & 2 ? r.z1 - in : r.z0 + in;
            if (rng.chance(0.25)) {
                prop(PropKind::Pillar, x, fy, z, {1.2f, float(rng.range(1.2, 2.5)), 1.2f});
                prop(PropKind::Broken, x + float(rng.range(-2.5, 2.5)), fy, z + float(rng.range(-2.5, 2.5)), {1.1f, 1.1f, 2.4f},
                     float(rng.range(0, 2 * PI)));
            } else {
                prop(PropKind::Pillar, x, fy, z, {1.2f, float(rng.range(5.5, 7.5)), 1.2f});
            }
        }
        if (rooms[i].kind == RoomKind::Chamber) {
            // rune stones near two walls, rubble, braziers
            for (int k = 0; k < 2; ++k) {
                const bool sideX = rng.chance(0.5);
                const float x = sideX ? (k ? r.x1 - 2.2f : r.x0 + 2.2f) : c.x + float(rng.range(-r.width() * 0.3, r.width() * 0.3));
                const float z = sideX ? c.y + float(rng.range(-r.depth() * 0.3, r.depth() * 0.3)) : (k ? r.z1 - 2.2f : r.z0 + 2.2f);
                prop(PropKind::RuneStone, x, fy, z, {0.9f, float(rng.range(2.4, 3.4)), 0.7f}, float(rng.range(0, 2 * PI)));
            }
            for (int k = 0; k < 3; ++k)
                prop(PropKind::Broken, c.x + float(rng.range(-r.width() * 0.4, r.width() * 0.4)), fy,
                     c.y + float(rng.range(-r.depth() * 0.4, r.depth() * 0.4)), {1.0f, 0.9f, float(rng.range(1.2, 2.6))}, float(rng.range(0, 2 * PI)));
            // two packs per chamber, later chambers bring brutes
            const int idx = int(std::count_if(rooms.begin(), rooms.begin() + std::ptrdiff_t(i), [](const Room& o) { return o.kind == RoomKind::Chamber; }));
            for (int k = 0; k < 2; ++k) {
                PackSpawn p;
                p.pos = {c.x + (k ? 0.22f : -0.22f) * r.width(), c.y + (k ? 0.2f : -0.2f) * r.depth()};
                const int warriors = rng.intRange(2, 3);
                for (int w = 0; w < warriors; ++w) p.members.push_back(EnemyKind::Warrior);
                if (idx >= 1 && (k == 1 || idx >= 3)) p.members.push_back(EnemyKind::Brute);
                d.packs.push_back(p);
            }
        }
        if (rooms[i].kind == RoomKind::Entrance) {
            for (int k = 0; k < 2; ++k) {
                prop(PropKind::Brazier, k ? r.x1 - 2.5f : r.x0 + 2.5f, fy, r.z0 + 2.5f, {1.0f, 1.0f, 1.0f});
                prop(PropKind::RuneStone, k ? c.x + 4.5f : c.x - 4.5f, fy, r.z1 - 2.0f, {0.9f, 3.0f, 0.7f}, k ? 0.2f : -0.2f);
            }
            d.entrance = {c.x, r.z0 + 3.0f};
        }
        if (rooms[i].kind == RoomKind::BossArena) {
            d.bossArena = r;
            d.bossPos = {c.x, c.y};
            prop(PropKind::RuneCircle, c.x, fy, c.y, {18.0f, 0.04f, 18.0f});
            for (int k = 0; k < 8; ++k) {  // ring of standing columns
                const float a = float(k) / 8.0f * 2 * PI + 0.39f;
                prop(PropKind::Pillar, c.x + std::cos(a) * 12.5f, fy, c.y + std::sin(a) * 12.5f, {1.4f, 8.0f, 1.4f});
            }
            for (int k = 0; k < 4; ++k)
                prop(PropKind::Brazier, k & 1 ? r.x1 - 2.5f : r.x0 + 2.5f, fy, k & 2 ? r.z1 - 2.5f : r.z0 + 2.5f, {1.2f, 1.2f, 1.2f});
        }
    }
    // a lone guard pack in some corridors
    for (const Room& r : rooms)
        if (r.kind == RoomKind::Corridor && r.r.overlaps(d.bossArena, 0.1f) == false && rng.chance(0.35)) d.packs.push_back({r.r.center(), {EnemyKind::Warrior, EnemyKind::Warrior}});

    // seal: the last metres of the corridor in front of the boss arena
    for (const Room& r : rooms) {
        if (r.kind != RoomKind::Corridor) continue;
        const Rect& a = d.bossArena;
        if (std::abs(r.r.z1 - a.z0) < 0.01f) d.seal = {r.r.x0, r.r.z1 - 1.5f, r.r.x1, r.r.z1};
        else if (std::abs(r.r.x1 - a.x0) < 0.01f) d.seal = {r.r.x1 - 1.5f, r.r.z0, r.r.x1, r.r.z1};
        else if (std::abs(r.r.x0 - a.x1) < 0.01f) d.seal = {r.r.x0, r.r.z0, r.r.x0 + 1.5f, r.r.z1};
        else continue;
        const Vec2 sc = d.seal.center();
        prop(PropKind::Seal, sc.x, d.floorY, sc.y, {d.seal.width(), 3.2f, d.seal.depth()});
    }

    // stairs from the terrain up to the entrance doorway, rune portal in front of them
    const Rect& e = rooms[0].r;
    const float ex = e.center().x;
    const float ground = hf.height(ex, e.z0 - WALL_T - stairsDepth);
    const int steps = std::max(2, int(std::ceil((fy - ground) / 0.3f)));
    for (int s = 0; s < steps; ++s) {
        const float top = fy - (fy - ground) * float(s) / float(steps);
        const float z = e.z0 - WALL_T - (float(s) + 0.5f) * stairsDepth / float(steps);
        prop(PropKind::Stairs, ex, bottom, z, {CORRIDOR_W, top - bottom, stairsDepth / float(steps) + 0.02f});
    }
    d.portal = {ex, e.z0 - WALL_T - stairsDepth - portalGap};
    d.portalYaw = PI;  // the arch faces the open world (-z)
    prop(PropKind::Portal, d.portal.x, hf.height(d.portal.x, d.portal.y) - 0.3f, d.portal.y, {5.2f, 6.0f, 1.0f});
    return d;
}

}  // namespace game
