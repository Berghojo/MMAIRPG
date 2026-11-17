#include "game/sim/dungeon.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float WALL_T = 0.9f;      // wall thickness (walls stand just outside the room rectangle)
constexpr float CORRIDOR_W = 5.0f;  // corridor width = doorway width
constexpr float CORRIDOR_H = 4.4f;  // sewer tunnels and doorways
constexpr float SLAB = 0.6f;        // ceiling and floor slab thickness
const char* NAMES[] = {"Pumpwerk der Unterstadt", "Kesselhallen der Unterstadt", "Sielwerk der Unterstadt", "Druckkammern der Unterstadt"};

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

float DungeonLayout::ceilingAt(float x, float z) const {
    float c = 1e9f;
    for (const Room& r : rooms) {
        if (!r.r.contains(x, z, -WALL_T)) continue;
        float h = r.height;
        if (r.spring > 0) {  // barrel vault along the long side: elliptical across the span (as built in generateDungeon)
            const bool alongX = r.r.width() >= r.r.depth();
            const Vec2 m = r.r.center();
            const float span = alongX ? r.r.depth() : r.r.width(), len = alongX ? r.r.width() : r.r.depth();
            const float across = alongX ? z - m.y : x - m.x, along = alongX ? x - m.x : z - m.y;
            const float u = std::min(1.0f, std::abs(across) / (span * 0.5f));
            h = r.spring + (r.height - r.spring) * std::sqrt(1.0f - u * u);
            // iron tie rods at the springing line (centre spring - 0.35, 0.35 thick): the room ends below them
            for (float t = -len * 0.5f + 3.0f; t < len * 0.5f - 2.0f; t += 4.5f)
                if (std::abs(along - t) < 0.15f + 0.4f) h = std::min(h, r.spring - 0.35f - 0.175f);
        }
        c = std::min(c, floorY + h);
    }
    return c;
}

void DungeonLayout::colliders(float x, float z, float radius, std::vector<Collider>& out) const {
    if (!bounds.contains(x, z, -radius)) return;
    for (const Prop& p : props) {
        if (p.kind != PropKind::Pillar && p.kind != PropKind::Boiler && p.kind != PropKind::Brazier && p.kind != PropKind::Scrap) continue;
        const float r = std::max(p.size.x, p.size.z) * 0.5f;
        const float dx = p.pos.x - x, dz = p.pos.z - z;
        if (dx * dx + dz * dz < (r + radius) * (r + radius)) out.push_back({p.pos.x, p.pos.z, r});
    }
}

DungeonLayout generateDungeon(const Heightfield& hf, Vec2 near, uint32_t seed, float minDist, float maxDist, float liftYaw) {
    Rng rng(seed ^ 0xd0d6e0u);
    Rng deco(seed ^ 0x57ea4u);  // props only: the room layout and packs keep their own stream
    DungeonLayout d;
    d.name = NAMES[seed % 4];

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
    // clear heights: sewer tunnels, vaulted halls, the tall turbine hall
    for (Room& r : rooms) {
        const float span = std::min(r.r.width(), r.r.depth());
        switch (r.kind) {
            case RoomKind::Corridor: r.height = CORRIDOR_H; break;
            case RoomKind::BossArena: r.height = 12.0f; break;
            default:
                r.height = r.kind == RoomKind::Entrance ? 8.0f : 9.5f;
                r.spring = r.height - std::min(span * 0.22f, 3.5f);
                break;
        }
    }

    Rect local = rooms[0].r;
    for (const Room& r : rooms)
        local = {std::min(local.x0, r.r.x0), std::min(local.z0, r.r.z0), std::max(local.x1, r.r.x1), std::max(local.z1, r.r.z1)};
    const Vec2 liftLocal{0, rooms[0].r.z0 - WALL_T - 4.0f};  // headframe just in front of the buried entrance hall
    local = {local.x0 - 2, liftLocal.y - 4, local.x1 + 2, local.z1 + 2};

    // ---------------------------------------------------------------- anchor: driest, gentlest lift site
    // candidates are lift positions (minDist..maxDist from `near`); the layout's anchor is the lift minus liftLocal
    Vec2 best = near - liftLocal;
    float bestScore = 1e9f;
    for (float r = minDist; r <= maxDist; r += 30)
        for (int k = 0; k < 24; ++k) {
            const float a = float(k) / 24.0f * 2 * PI + r * 0.01f;
            const Vec2 c{near.x + std::cos(a) * r, near.y + std::sin(a) * r};
            float lo = 1e9f, hi = -1e9f;
            bool plateau = false;
            for (float z = -4; z <= 4; z += 2)
                for (float x = -4; x <= 4; x += 2) {
                    const float h = hf.height(c.x + x, c.y + z, 6);
                    lo = std::min(lo, h), hi = std::max(hi, h);
                    plateau = plateau || hf.plateauMask(c.x + x, c.y + z) > 0.0f;
                }
            if (lo < 2.5f) continue;  // no lift in a lake
            // CITY: a searched site never lands in the district's streets; an exact site (r = 0, the city's own
            // pumping-station yard) may stand on the plateau
            if (plateau && r > 0) continue;
            const float score = (hi - lo) + r * 0.004f + std::max(0.0f, hf.forest(c.x, c.y) - 0.5f) * 4;
            if (score < bestScore) bestScore = score, best = c - liftLocal;
            if (r <= 0) break;  // one sample at the centre
        }
    auto W = [&](Rect r) { return Rect{r.x0 + best.x, r.z0 + best.y, r.x1 + best.x, r.z1 + best.y}; };
    for (Room& r : rooms) r.r = W(r.r);
    d.bounds = W(local);
    // bury everything: the terrain stays at least 3 m above the highest ceiling (it also shadows the sun)
    float minH = 1e9f;
    for (const Room& r : rooms)
        for (float z = r.r.z0 - WALL_T - 2; z <= r.r.z1 + WALL_T + 2; z += 2)
            for (float x = r.r.x0 - WALL_T - 2; x <= r.r.x1 + WALL_T + 2; x += 2) minH = std::min(minH, hf.height(x, z));
    d.roofY = minH - 3.0f;
    d.floorY = d.roofY - 12.0f - SLAB;
    const float fy = d.floorY;

    // ---------------------------------------------------------------- props
    auto prop = [&](PropKind k, Vec3 p, Vec3 size, float yaw = 0, float pitch = 0) { d.props.push_back({k, p, size, yaw, deco.nextU32(), pitch}); };
    auto light = [&](Vec3 p, Vec3 c, float r) { d.lights.push_back({p, c, r, true}); };
    auto vent = [&](Vec3 p, Vec3 dir, float r, Vec3 c = {0.9f, 0.9f, 0.88f}) { d.vents.push_back({p, normalize(dir), r, c, true}); };
    const Vec3 FLAME{3.2f, 1.25f, 0.35f}, FURNACE{4.0f, 1.3f, 0.25f}, PHOSPHOR{0.55f, 1.0f, 0.35f}, LAMP{2.6f, 1.9f, 1.0f};
    auto yawOf = [](Vec2 dir) { return std::atan2(dir.x, dir.y); };
    // a gauge on a short stub pipe out of a wall, facing `in`
    auto gauge = [&](Vec3 at, Vec2 in) {
        prop(PropKind::Pipe, at - Vec3{in.x, 0, in.y} * 0.35f, {0.08f, 0.08f, 0.3f}, yawOf(in));
        prop(PropKind::Gauge, at, {0.5f, 0.5f, 0.12f}, yawOf(in));
        light(at + Vec3{in.x, 0, in.y} * 0.3f, PHOSPHOR * 0.6f, 2.5f);
    };
    // a pipe along a run, with flanges and now and then a leaking one
    auto pipeRun = [&](Vec3 a, Vec3 b, float diam, Vec2 in) {
        const Vec3 dvec = b - a;
        const float len = length(dvec);
        if (len < 1.0f) return;
        const Vec3 dir = dvec * (1.0f / len);
        const float yaw = yawOf({dir.x, dir.z});
        prop(PropKind::Pipe, a, {diam, diam, len}, yaw);
        for (float t = 1.5f; t < len - 0.5f; t += 3.5f) {
            prop(PropKind::Pipe, a + dir * (t - 0.07f), {diam * 1.4f, diam * 1.4f, 0.14f}, yaw);
            if (deco.chance(0.08)) vent(a + dir * t + Vec3{in.x, 0, in.y} * diam * 0.7f, Vec3{in.x, 0.6f, in.y}, 0.35f);
        }
    };

    for (size_t i = 0; i < rooms.size(); ++i) {
        const Room& room = rooms[i];
        const Rect& r = room.r;
        const Vec2 c = r.center();
        const bool corridor = room.kind == RoomKind::Corridor;
        const float H = room.height;
        prop(PropKind::Floor, {c.x, fy - SLAB, c.y}, {r.width() + 2 * WALL_T, SLAB, r.depth() + 2 * WALL_T});
        // ---- walls along every edge (doorways where rooms connect), pipes along the inside
        for (int e = 0; e < 4; ++e) {
            const bool alongX = e < 2;
            const float a0 = alongX ? r.x0 - WALL_T : r.z0 - WALL_T, a1 = alongX ? r.x1 + WALL_T : r.z1 + WALL_T;
            const float line = e == 0 ? r.z0 - WALL_T / 2 : e == 1 ? r.z1 + WALL_T / 2 : e == 2 ? r.x0 - WALL_T / 2 : r.x1 + WALL_T / 2;
            const Vec2 in = e == 0 ? Vec2{0, 1} : e == 1 ? Vec2{0, -1} : e == 2 ? Vec2{1, 0} : Vec2{-1, 0};
            const float face = e == 0 ? r.z0 : e == 1 ? r.z1 : e == 2 ? r.x0 : r.x1;  // inner wall face
            std::vector<Gap> gaps = edgeGaps(rooms, i, e);
            std::sort(gaps.begin(), gaps.end(), [](const Gap& g0, const Gap& g1) { return g0.a < g1.a; });
            auto block = [&](float t0, float t1, float y0, float y1) {
                const float mid = (t0 + t1) * 0.5f;
                if (alongX) prop(PropKind::Wall, {mid, y0, line}, {t1 - t0, y1 - y0, WALL_T});
                else prop(PropKind::Wall, {line, y0, mid}, {WALL_T, y1 - y0, t1 - t0});
            };
            auto at = [&](float t, float y, float off) {  // point on the inner face of this edge
                return alongX ? Vec3{t, y, face + in.y * off} : Vec3{face + in.x * off, y, t};
            };
            float t = a0;
            for (const Gap& g : gaps) {
                if (g.a - t > 0.05f) {
                    block(t, g.a, fy - 0.05f, fy + H + SLAB);
                    const float lo = std::max(t, alongX ? r.x0 : r.z0) + 0.2f, hi = g.a - 0.2f;
                    if (corridor) pipeRun(at(lo, fy + 3.5f, 0.3f), at(hi, fy + 3.5f, 0.3f), 0.3f, in);
                    else pipeRun(at(lo, fy + 3.0f, 0.4f), at(hi, fy + 3.0f, 0.4f), 0.36f, in), pipeRun(at(lo, fy + 3.6f, 0.3f), at(hi, fy + 3.6f, 0.3f), 0.2f, in);
                }
                if (H > CORRIDOR_H) block(g.a, g.b, fy + CORRIDOR_H, fy + H + SLAB);  // lintel over the doorway
                t = std::max(t, g.b);
            }
            if (a1 - t > 0.05f) {
                block(t, a1, fy - 0.05f, fy + H + SLAB);
                const float lo = std::max(t, alongX ? r.x0 : r.z0) + 0.2f, hi = std::min(a1, alongX ? r.x1 : r.z1) - 0.2f;
                if (corridor) pipeRun(at(lo, fy + 3.5f, 0.3f), at(hi, fy + 3.5f, 0.3f), 0.3f, in);
                else pipeRun(at(lo, fy + 3.0f, 0.4f), at(hi, fy + 3.0f, 0.4f), 0.36f, in), pipeRun(at(lo, fy + 3.6f, 0.3f), at(hi, fy + 3.6f, 0.3f), 0.2f, in);
            }
            // gauges on the long walls of halls
            if (!corridor && room.kind != RoomKind::BossArena && gaps.empty() && deco.chance(0.7)) {
                const float span = alongX ? r.width() : r.depth();
                const float t0 = (alongX ? c.x : c.y) + float(deco.range(-span * 0.3, span * 0.3));
                for (int k = 0; k < 2; ++k) gauge(at(t0 + float(k) * 0.8f, fy + 1.8f + float(k) * 0.25f, 0.12f), in);
                prop(PropKind::Valve, at(t0 + 1.8f, fy + 1.4f, 0.25f), {0.55f, 0.55f, 0.55f}, yawOf(in));
                prop(PropKind::Pipe, at(t0 + 1.8f, fy + 1.4f, 0.0f), {0.12f, 0.12f, 0.25f}, yawOf(in));
            }
        }
        // ---- ceiling: flat slab over tunnels and the turbine hall, brick barrel vault over halls
        prop(PropKind::Ceiling, {c.x, fy + H, c.y}, {r.width() + 2 * WALL_T, SLAB, r.depth() + 2 * WALL_T});
        if (room.spring > 0) {
            const bool alongX = r.width() >= r.depth();  // the vault runs along the long side
            const float span = alongX ? r.depth() : r.width(), len = alongX ? r.width() : r.depth();
            const float yaw = alongX ? PI / 2 : 0.0f;
            prop(PropKind::Vault, {c.x, fy + room.spring, c.y}, {span, H - room.spring + 0.05f, len + 2 * WALL_T}, yaw);
            for (float t = -len * 0.5f + 3.0f; t < len * 0.5f - 2.0f; t += 4.5f) {  // iron tie rods at the springing line (ceilingAt mirrors them)
                const Vec3 p = alongX ? Vec3{c.x + t, fy + room.spring - 0.35f, c.y} : Vec3{c.x, fy + room.spring - 0.35f, c.y + t};
                prop(PropKind::Girder, p, {span + 2 * WALL_T, 0.35f, 0.3f}, yaw);
            }
        }
        if (corridor) {
            // drain gratings with rising steam in some tunnels
            if (deco.chance(0.6)) {
                prop(PropKind::Grating, {c.x, fy, c.y}, {1.4f, 0.03f, 1.4f});
                vent({c.x, fy + 0.05f, c.y}, {0, 1, 0}, 0.8f);
            }
            continue;
        }
        // ---- cast-iron columns in the corners of halls
        const float in = 1.3f;
        const float colH = room.kind == RoomKind::BossArena ? H : room.spring;
        for (int k = 0; k < 4; ++k) {
            const float x = k & 1 ? r.x1 - in : r.x0 + in, z = k & 2 ? r.z1 - in : r.z0 + in;
            prop(PropKind::Pillar, {x, fy, z}, {0.9f, colH, 0.9f});
        }
        if (room.kind == RoomKind::Chamber) {
            const int idx = int(std::count_if(rooms.begin(), rooms.begin() + std::ptrdiff_t(i), [](const Room& o) { return o.kind == RoomKind::Chamber; }));
            // feature wall: a long wall without doorways if there is one
            int fe = -1;
            for (int e = 0; e < 4 && fe < 0; ++e)
                if (edgeGaps(rooms, i, e).empty() && (e < 2 ? r.width() : r.depth()) >= 15.0f) fe = e;
            const Vec2 fin = fe == 0 ? Vec2{0, 1} : fe == 1 ? Vec2{0, -1} : fe == 2 ? Vec2{1, 0} : Vec2{-1, 0};
            auto onWall = [&](float t, float y, float off) {  // t: -0.5..0.5 along the feature wall
                const bool ax = fe < 2;
                const float face = fe == 0 ? r.z0 : fe == 1 ? r.z1 : fe == 2 ? r.x0 : r.x1;
                const float along = ax ? c.x + t * r.width() : c.y + t * r.depth();
                return ax ? Vec3{along, y, face + fin.y * off} : Vec3{face + fin.x * off, y, along};
            };
            const int theme = (idx + int(seed)) % 3;  // 0 boiler hall, 1 pump hall, 2 cistern
            if (fe >= 0 && theme == 0) {
                for (float t : {-0.22f, 0.22f}) {
                    const Vec3 p = onWall(t, fy, 2.2f);
                    prop(PropKind::Boiler, p, {2.4f, 4.4f, 2.4f}, yawOf(fin));
                    light(p + Vec3{fin.x, 0, fin.y} * 1.4f + Vec3{0, 0.9f, 0}, FURNACE, 7.0f);
                    vent(p + Vec3{0, 5.2f, 0}, {0, 1, 0}, 0.6f, {1.0f, 0.95f, 0.88f});
                    prop(PropKind::Pipe, p + Vec3{0, 4.9f, 0}, {0.5f, 0.5f, H - 4.9f}, 0, PI / 2);  // flue into the vault
                }
            } else if (fe >= 0 && theme == 1) {
                prop(PropKind::Gear, onWall(-0.12f, fy + 3.4f, 0.35f), {4.2f, 4.2f, 0.4f}, yawOf(fin));
                prop(PropKind::Gear, onWall(0.12f, fy + 4.6f, 0.35f), {2.4f, 2.4f, 0.35f}, yawOf(fin));
                prop(PropKind::Girder, onWall(-0.12f, fy + 0.0f, 0.6f), {1.4f, 1.2f, 0.9f}, yawOf(fin));  // bearing block
                for (int k = 0; k < 3; ++k) prop(PropKind::Valve, onWall(0.3f + 0.06f * float(k), fy + 1.4f, 0.3f), {0.5f, 0.5f, 0.5f}, yawOf(fin));
                gauge(onWall(-0.36f, fy + 1.9f, 0.12f), fin);
                vent(onWall(0.12f, fy + 2.0f, 0.6f), Vec3{fin.x, 0.3f, fin.y}, 0.5f);
            } else if (fe >= 0) {
                // cistern: drain channel down the middle, catwalk with a railing along the feature wall
                const bool ax = fe < 2;
                prop(PropKind::Grating, {c.x, fy, c.y}, ax ? Vec3{r.width() * 0.75f, 0.03f, 1.6f} : Vec3{1.6f, 0.03f, r.depth() * 0.75f});
                for (float t : {-0.25f, 0.0f, 0.25f}) vent(Vec3{c.x, fy + 0.05f, c.y} + (ax ? Vec3{t * r.width(), 0, 0} : Vec3{0, 0, t * r.depth()}), {0, 1, 0}, 0.7f);
                const float deckY = fy + 4.2f, len = (ax ? r.width() : r.depth()) - 2 * in - 1.0f;
                const Vec3 deck = onWall(0, deckY, 0.7f);
                prop(PropKind::Girder, deck, ax ? Vec3{len, 0.2f, 1.4f} : Vec3{1.4f, 0.2f, len});
                const Vec3 edge = onWall(0, deckY + 0.2f, 1.35f);
                prop(PropKind::Rail, edge, {0.06f, 1.0f, len}, ax ? PI / 2 : 0.0f);
                for (float t = -0.4f; t <= 0.41f; t += 0.2f) prop(PropKind::Girder, onWall(t, fy, 1.3f), {0.2f, 4.2f, 0.2f});  // struts
            }
            // gas braziers on the side walls, scrap
            for (int k = 0; k < 2; ++k) {
                const Vec3 p = (fe == 0 || fe == 1) ? Vec3{k ? r.x1 - 2.2f : r.x0 + 2.2f, fy, c.y} : Vec3{c.x, fy, k ? r.z1 - 2.2f : r.z0 + 2.2f};
                prop(PropKind::Brazier, p, {0.9f, 1.1f, 0.9f});
                light(p + Vec3{0, 1.4f, 0}, FLAME, 9.0f);
            }
            for (int k = 0; k < 3; ++k)
                prop(PropKind::Scrap, {c.x + float(deco.range(-r.width() * 0.4, r.width() * 0.4)), fy, c.y + float(deco.range(-r.depth() * 0.4, r.depth() * 0.4))},
                     {float(deco.range(0.8, 1.3)), float(deco.range(0.6, 1.1)), float(deco.range(0.8, 1.6))}, float(deco.range(0, 2 * PI)));
            // two packs per chamber, later chambers bring brutes
            for (int k = 0; k < 2; ++k) {
                PackSpawn p;
                p.pos = {c.x + (k ? 0.22f : -0.22f) * r.width(), c.y + (k ? 0.2f : -0.2f) * r.depth()};
                const int warriors = rng.intRange(2, 3);
                for (int w = 0; w < warriors; ++w) p.members.push_back(EnemyKind::Warrior);
                if (idx >= 1 && (k == 1 || idx >= 3)) p.members.push_back(EnemyKind::Brute);
                d.packs.push_back(p);
            }
        }
        if (room.kind == RoomKind::Entrance) {
            // the lift cage the party arrives in, against the south wall
            prop(PropKind::LiftCage, {c.x, fy, r.z0 + 1.3f}, {3.2f, 3.6f, 2.6f});
            light({c.x, fy + 3.3f, r.z0 + 1.3f}, LAMP, 8.0f);
            for (int k = 0; k < 2; ++k) {
                const Vec3 p{k ? r.x1 - 2.5f : r.x0 + 2.5f, fy, r.z0 + 2.5f};
                prop(PropKind::Brazier, p, {0.9f, 1.1f, 0.9f});
                light(p + Vec3{0, 1.4f, 0}, FLAME, 9.0f);
                gauge({k ? r.x1 - 0.12f : r.x0 + 0.12f, fy + 1.8f, c.y + 1.5f}, {k ? -1.0f : 1.0f, 0});
            }
            d.entrance = {c.x, r.z0 + 10.0f};  // clear of the cage: room to look back at the lift
        }
        if (room.kind == RoomKind::BossArena) {
            d.bossArena = r;
            d.bossPos = {c.x, c.y};
            prop(PropKind::FloorSeal, {c.x, fy, c.y}, {18.0f, 0.04f, 18.0f});
            for (int k = 0; k < 8; ++k) {  // ring of cast-iron columns carrying the turbine hall roof
                const float a = float(k) / 8.0f * 2 * PI + 0.39f;
                prop(PropKind::Pillar, {c.x + std::cos(a) * 12.5f, fy, c.y + std::sin(a) * 12.5f}, {1.1f, H, 1.1f});
                const float b = a + PI / 8;
                vent({c.x + std::cos(b) * 9.6f, fy + 0.05f, c.y + std::sin(b) * 9.6f}, {0, 1, 0}, 0.9f, {1.0f, 0.93f, 0.85f});
            }
            for (float t : {-9.0f, 0.0f, 9.0f}) prop(PropKind::Girder, {c.x, fy + H - 0.8f, c.y + t}, {r.width() + 2 * WALL_T, 0.8f, 0.6f});
            for (int k = 0; k < 4; ++k) {
                const Vec3 p{k & 1 ? r.x1 - 2.5f : r.x0 + 2.5f, fy, k & 2 ? r.z1 - 2.5f : r.z0 + 2.5f};
                prop(PropKind::Brazier, p, {1.1f, 1.2f, 1.1f});
                light(p + Vec3{0, 1.5f, 0}, FLAME, 11.0f);
            }
            // boilers on the walls without a doorway
            for (int e = 0; e < 4; ++e) {
                if (!edgeGaps(rooms, i, e).empty()) continue;
                const Vec2 fin = e == 0 ? Vec2{0, 1} : e == 1 ? Vec2{0, -1} : e == 2 ? Vec2{1, 0} : Vec2{-1, 0};
                const Vec3 p = e == 0 ? Vec3{c.x, fy, r.z0 + 2.4f} : e == 1 ? Vec3{c.x, fy, r.z1 - 2.4f} : e == 2 ? Vec3{r.x0 + 2.4f, fy, c.y} : Vec3{r.x1 - 2.4f, fy, c.y};
                prop(PropKind::Boiler, p, {3.0f, 5.5f, 3.0f}, yawOf(fin));
                light(p + Vec3{fin.x, 0, fin.y} * 1.7f + Vec3{0, 1.0f, 0}, FURNACE, 9.0f);
                vent(p + Vec3{0, 6.4f, 0}, {0, 1, 0}, 0.8f, {1.0f, 0.95f, 0.88f});
                prop(PropKind::Pipe, p + Vec3{0, 6.1f, 0}, {0.7f, 0.7f, H - 6.1f}, 0, PI / 2);
            }
        }
    }
    // a lone guard pack in some corridors
    for (const Room& r : rooms)
        // (rolled exactly as before; none in the corridors off the lift hall: the party arrives 10 m into it)
        if (r.kind == RoomKind::Corridor && r.r.overlaps(d.bossArena, 0.1f) == false && rng.chance(0.35) && !r.r.overlaps(rooms[0].r, 0.1f))
            d.packs.push_back({r.r.center(), {EnemyKind::Warrior, EnemyKind::Warrior}});

    // seal: the last metres of the corridor in front of the boss arena, a bulkhead frame with a steam curtain
    for (const Room& r : rooms) {
        if (r.kind != RoomKind::Corridor) continue;
        const Rect& a = d.bossArena;
        if (std::abs(r.r.z1 - a.z0) < 0.01f) d.seal = {r.r.x0, r.r.z1 - 1.5f, r.r.x1, r.r.z1};
        else if (std::abs(r.r.x1 - a.x0) < 0.01f) d.seal = {r.r.x1 - 1.5f, r.r.z0, r.r.x1, r.r.z1};
        else if (std::abs(r.r.x0 - a.x1) < 0.01f) d.seal = {r.r.x0, r.r.z0, r.r.x0 + 1.5f, r.r.z1};
        else continue;
        const Vec2 sc = d.seal.center();
        prop(PropKind::Seal, {sc.x, fy, sc.y}, {d.seal.width(), CORRIDOR_H, d.seal.depth()});
        const bool acrossX = d.seal.width() > d.seal.depth();
        prop(PropKind::Girder, {sc.x, fy + CORRIDOR_H - 0.5f, sc.y}, acrossX ? Vec3{CORRIDOR_W, 0.5f, 0.5f} : Vec3{0.5f, 0.5f, CORRIDOR_W});
        for (float s : {-1.0f, 1.0f}) {
            const Vec3 post = acrossX ? Vec3{sc.x + s * (CORRIDOR_W * 0.5f - 0.18f), fy, sc.y} : Vec3{sc.x, fy, sc.y + s * (CORRIDOR_W * 0.5f - 0.18f)};
            prop(PropKind::Girder, post, {0.36f, CORRIDOR_H, 0.36f});
            vent(post + Vec3{0, 0.3f, 0}, acrossX ? Vec3{-s, 0.4f, 0} : Vec3{0, 0.4f, -s}, 0.5f);
        }
    }

    // the lift headframe in the open world
    d.portal = {best.x + liftLocal.x, best.y + liftLocal.y};
    d.portalYaw = liftYaw;  // only the surface headframe turns; the shaft below is a vertical cut
    const Vec2 gate{std::sin(liftYaw), std::cos(liftYaw)}, stack = liftStackOffset(liftYaw);
    const float g = hf.height(d.portal.x, d.portal.y);
    prop(PropKind::Lift, {d.portal.x, g - 0.3f, d.portal.y}, {4.2f, 9.0f, 4.2f}, d.portalYaw);
    d.lights.push_back({{d.portal.x + gate.x * 2.3f, g + 3.4f, d.portal.y + gate.y * 2.3f}, LAMP, 9.0f, false});
    d.vents.push_back({{d.portal.x + stack.x, g + 9.2f, d.portal.y + stack.y}, {0, 1, 0}, 0.8f, {0.9f, 0.9f, 0.88f}, false});
    return d;
}

}  // namespace game
