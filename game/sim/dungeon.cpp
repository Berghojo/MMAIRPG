#include "game/sim/dungeon.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float WALL_T = 0.9f;  // wall thickness (walls stand just outside the room rectangle)
constexpr float SLAB = 0.6f;    // ceiling and floor slab thickness
constexpr float DOOR_H = 5.0f;  // tunnels and doorways

}  // namespace

const char* raidBossName(RaidBoss b) {
    switch (b) {
        case RaidBoss::Kernwaechter: return "Der Kernwaechter";
        case RaidBoss::Dampfladung: return "Die Dampfladung";
        case RaidBoss::Geistermaschine: return "Die Geistermaschine";
    }
    return "";
}

template <class F>
void DungeonLayout::forRoomsAt(float x, float z, F&& f) const {
    if (gw_ <= 0) {  // no index (hand-made layout): every room
        for (size_t i = 0; i < rooms.size(); ++i) f(int(i));
        return;
    }
    const int i = int(std::floor((x - bounds.x0) / cell_)), j = int(std::floor((z - bounds.z0) / cell_));
    if (i < 0 || j < 0 || i >= gw_ || j >= gh_) return;
    const size_t c = size_t(j) * size_t(gw_) + size_t(i);
    for (uint32_t k = cellStart_[c]; k < cellStart_[c + 1]; ++k) f(int(cellRooms_[k]));
}

void DungeonLayout::buildIndex() {
    const float grow = WALL_T + 0.2f;
    gw_ = std::max(1, int(std::ceil(bounds.width() / cell_)));
    gh_ = std::max(1, int(std::ceil(bounds.depth() / cell_)));
    std::vector<std::vector<uint16_t>> cells(size_t(gw_) * size_t(gh_));
    for (size_t r = 0; r < rooms.size(); ++r) {
        const Rect& q = rooms[r].r;
        const int i0 = std::max(0, int(std::floor((q.x0 - grow - bounds.x0) / cell_))), i1 = std::min(gw_ - 1, int(std::floor((q.x1 + grow - bounds.x0) / cell_)));
        const int j0 = std::max(0, int(std::floor((q.z0 - grow - bounds.z0) / cell_))), j1 = std::min(gh_ - 1, int(std::floor((q.z1 + grow - bounds.z0) / cell_)));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i) cells[size_t(j) * size_t(gw_) + size_t(i)].push_back(uint16_t(r));
    }
    cellStart_.assign(cells.size() + 1, 0);
    cellRooms_.clear();
    for (size_t c = 0; c < cells.size(); ++c) {
        cellStart_[c] = uint32_t(cellRooms_.size());
        cellRooms_.insert(cellRooms_.end(), cells[c].begin(), cells[c].end());
    }
    cellStart_.back() = uint32_t(cellRooms_.size());
    solids.clear();
    for (const Prop& p : props)
        if (p.kind == PropKind::Pillar || p.kind == PropKind::Boiler || p.kind == PropKind::Brazier || p.kind == PropKind::Scrap ||
            p.kind == PropKind::ReactorColumn)
            solids.push_back({p.pos.x, p.pos.z, std::max(p.size.x, p.size.z) * 0.5f});
}

int DungeonLayout::roomAt(float x, float z, uint64_t down) const {
    int found = -1;
    forRoomsAt(x, z, [&](int i) {
        const Room& r = rooms[size_t(i)];
        if (found >= 0 || r.kind == RoomKind::Pool || (r.segment >= 0 && r.segment < 64 && ((down >> r.segment) & 1u))) return;
        if (r.r.contains(x, z, -0.01f)) found = i;
    });
    return found;
}

bool DungeonLayout::walkable(float x, float z, float margin, uint64_t down) const {
    if (roomAt(x, z, down) < 0) return false;
    if (margin <= 0) return true;
    // margin only applies against walls and holes, not across doorways into a neighbouring room
    return roomAt(x - margin, z, down) >= 0 && roomAt(x + margin, z, down) >= 0 && roomAt(x, z - margin, down) >= 0 && roomAt(x, z + margin, down) >= 0;
}

int DungeonLayout::sectionAt(float x, float z) const {
    int best = -1;
    forRoomsAt(x, z, [&](int i) {
        if (best < 0 && rooms[size_t(i)].r.contains(x, z, -0.01f)) best = rooms[size_t(i)].section;
    });
    if (best >= 0) return best;
    for (size_t k = 0; k < sections.size(); ++k)
        if (sections[k].area.contains(x, z)) return int(k);
    return 0;
}

bool DungeonLayout::onPlatform(float x, float z) const {
    bool on = false;
    forRoomsAt(x, z, [&](int i) { on = on || rooms[size_t(i)].r.contains(x, z, -WALL_T - 0.1f); });
    return on;
}

float DungeonLayout::ceilingAt(float x, float z) const {
    float c = 1e9f;
    forRoomsAt(x, z, [&](int i) {
        const Room& r = rooms[size_t(i)];
        if (!r.r.contains(x, z, -WALL_T)) return;
        float h = r.height;
        if (r.spring > 0) {  // barrel vault along the long side: elliptical across the span
            const bool alongX = r.r.width() >= r.r.depth();
            const Vec2 m = r.r.center();
            const float span = alongX ? r.r.depth() : r.r.width(), len = alongX ? r.r.width() : r.r.depth();
            const float across = alongX ? z - m.y : x - m.x, along = alongX ? x - m.x : z - m.y;
            const float u = std::min(1.0f, std::abs(across) / (span * 0.5f));
            h = r.spring + (r.height - r.spring) * std::sqrt(1.0f - u * u);
            for (float t = -len * 0.5f + 3.0f; t < len * 0.5f - 2.0f; t += 4.5f)
                if (std::abs(along - t) < 0.15f + 0.4f) h = std::min(h, r.spring - 0.35f - 0.175f);
        }
        c = std::min(c, floorY + h);
    });
    return c;
}

void DungeonLayout::colliders(float x, float z, float radius, std::vector<Collider>& out) const {
    if (!bounds.contains(x, z, -radius)) return;
    for (const Collider& c : solids) {
        const float dx = c.x - x, dz = c.z - z;
        if (dx * dx + dz * dz < (c.radius + radius) * (c.radius + radius)) out.push_back(c);
    }
}

DungeonLayout generateDungeon(const Heightfield& hf, Vec2 near, uint32_t seed, float minDist, float maxDist, float liftYaw) {
    Rng rng(seed ^ 0xd0d6e0u);
    Rng deco(seed ^ 0x57ea4u);  // props only: the plan and the packs keep their own stream
    DungeonLayout d;
    d.name = "Atoxic - Der Reaktor";

    // ---------------------------------------------------------------- rooms (local space, the raid runs towards +z)
    std::vector<Room>& rooms = d.rooms;
    auto room = [&](Rect r, RoomKind k, float h, int sec, int seg = -1) {
        Room q;
        q.r = r, q.kind = k, q.height = h, q.section = sec, q.segment = seg;
        rooms.push_back(q);
    };
    // 1 Eingang - Die Wartungstunnel: lift hall and a long, warm-lit maintenance tunnel with rails
    room({-9, -7, 9, 7}, RoomKind::Entrance, 7, 0);
    room({-4, 7, 4, 47}, RoomKind::Corridor, 6, 0);
    // 2 Die Giftkammern: walkways around two toxic pools, an aisle down the middle, catwalks across (seeded)
    const float H1 = 10;
    room({-20, 47, 20, 53}, RoomKind::Chamber, H1, 1);
    room({-20, 81, 20, 87}, RoomKind::Chamber, H1, 1);
    room({-20, 53, -16, 81}, RoomKind::Chamber, H1, 1);
    room({16, 53, 20, 81}, RoomKind::Chamber, H1, 1);
    room({-3, 53, 3, 81}, RoomKind::Chamber, H1, 1);
    const float cw = 60.0f + float(rng.intRange(0, 8)), ce = 58.0f + float(rng.intRange(0, 14));
    room({-16, cw - 1.5f, -3, cw + 1.5f}, RoomKind::Chamber, H1, 1);  // catwalks
    room({3, ce - 1.5f, 16, ce + 1.5f}, RoomKind::Chamber, H1, 1);
    room({-16, 53, -3, 81}, RoomKind::Pool, H1, 1);
    room({3, 53, 16, 81}, RoomKind::Pool, H1, 1);
    room({-3, 87, 3, 95}, RoomKind::Corridor, DOOR_H, 2);
    // 3 Der Reaktor-Kern: a round hall (union of rectangles inscribed in a 25 m circle) around the reactor core
    const Vec2 c2{0, 119.5f};
    const float HALF[][2] = {{24.5f, 5}, {22.5f, 10}, {19, 16}, {16, 19}, {10, 22.5f}, {5, 24.5f}};
    for (const auto& h : HALF) room({c2.x - h[0], c2.y - h[1], c2.x + h[0], c2.y + h[1]}, RoomKind::BossArena, 20, 2);
    room({-3, 144, 3, 152}, RoomKind::Corridor, DOOR_H, 2);
    // 4 Die Steuerplattformen: pump gallery with trash, then a landing, 3x3 destructible platforms and the gun deck
    room({-10, 152, 10, 166}, RoomKind::Chamber, 9, 3);
    room({-3, 166, 3, 172}, RoomKind::Corridor, DOOR_H, 3);
    room({-21, 172, 21, 178}, RoomKind::BossArena, 18, 3);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            room({-21.0f + 14.0f * float(c), 178.0f + 10.0f * float(r), -7.0f + 14.0f * float(c), 188.0f + 10.0f * float(r)}, RoomKind::BossArena, 18, 3, r * 3 + c);
    room({-21, 208, 21, 216}, RoomKind::BossArena, 18, 3);
    room({-3, 216, 3, 224}, RoomKind::Corridor, DOOR_H, 3);
    // 5 Der Zusammenbruch: a broken passage, then a 4x4 floor of pieces that crumbles from the outside in
    room({-8, 224, 8, 236}, RoomKind::Chamber, 9, 4);
    room({-3, 236, 3, 242}, RoomKind::Corridor, DOOR_H, 4);
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            room({-18.0f + 9.0f * float(c), 242.0f + 9.0f * float(r), -9.0f + 9.0f * float(c), 251.0f + 9.0f * float(r)}, RoomKind::BossArena, 16, 4,
                 9 + r * 4 + c);

    float maxH = 0;
    Rect local = rooms[0].r;
    for (const Room& r : rooms) {
        local = {std::min(local.x0, r.r.x0), std::min(local.z0, r.r.z0), std::max(local.x1, r.r.x1), std::max(local.z1, r.r.z1)};
        maxH = std::max(maxH, r.height);
    }
    const Vec2 liftLocal{0, rooms[0].r.z0 - WALL_T - 4.0f};  // headframe just in front of the buried lift hall
    local = {local.x0 - 2, liftLocal.y - 4, local.x1 + 2, local.z1 + 2};

    // ---------------------------------------------------------------- anchor: driest, gentlest lift site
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
            // CITY: a searched site never lands in the district's streets; an exact site (r = 0) may stand on the plateau
            if (plateau && r > 0) continue;
            const float score = (hi - lo) + r * 0.004f + std::max(0.0f, hf.forest(c.x, c.y) - 0.5f) * 4;
            if (score < bestScore) bestScore = score, best = c - liftLocal;
            if (r <= 0) break;  // one sample at the centre
        }
    const Vec2 O = best;
    auto W = [&](Rect r) { return Rect{r.x0 + O.x, r.z0 + O.y, r.x1 + O.x, r.z1 + O.y}; };
    auto P = [&](float x, float z) { return Vec2{x + O.x, z + O.y}; };
    for (Room& r : rooms) r.r = W(r.r);
    d.bounds = W(local);
    // bury everything: the terrain stays at least 3 m above the highest ceiling (it also shadows the sun)
    float minH = 1e9f;
    for (const Room& r : rooms)
        for (float z = r.r.z0 - WALL_T - 2; z <= r.r.z1 + WALL_T + 2; z += 2)
            for (float x = r.r.x0 - WALL_T - 2; x <= r.r.x1 + WALL_T + 2; x += 2) minH = std::min(minH, hf.height(x, z));
    d.roofY = minH - 3.0f;
    d.floorY = d.roofY - maxH - SLAB;
    const float fy = d.floorY;

    d.sections = {{"Eingang - Die Wartungstunnel", W({-9, -7, 9, 47}), 0.0f},
                  {"Die Giftkammern", W({-20, 47, 20, 87}), 0.15f},
                  {"Der Reaktor-Kern", W({-25, 87, 25, 152}), 0.0f},
                  {"Die Steuerplattformen", W({-21, 152, 21, 224}), 0.0f},
                  {"Der Zusammenbruch", W({-18, 224, 18, 278}), 0.0f}};
    auto site = [&](RaidBoss b, int sec, Rect arena, Vec2 pos, Rect entry, Rect exit, Vec2 rally, int seg0, int segs) {
        BossSite s;
        s.boss = b, s.section = sec, s.arena = W(arena), s.pos = P(pos.x, pos.y), s.yaw = PI;
        s.entry = W(entry), s.exit = exit.width() > 0 ? W(exit) : Rect{};
        s.rally = P(rally.x, rally.y), s.firstSegment = seg0, s.segments = segs;
        d.bossSites.push_back(s);
    };
    site(RaidBoss::Kernwaechter, 2, {-24.5f, 95, 24.5f, 144}, {0, 123.5f}, {-3, 93.5f, 3, 95}, {-3, 144, 3, 145.5f}, {0, 89}, -1, 0);
    site(RaidBoss::Dampfladung, 3, {-21, 172, 21, 216}, {0, 212.5f}, {-3, 170.5f, 3, 172}, {-3, 216, 3, 217.5f}, {0, 161}, 0, 9);
    site(RaidBoss::Geistermaschine, 4, {-18, 242, 18, 278}, {0, 260}, {-3, 240.5f, 3, 242}, {}, {0, 231}, 9, 16);
    d.bossArena = d.bossSites.back().arena;
    d.bossPos = d.bossSites.back().pos;
    d.seal = d.bossSites.back().entry;
    d.entrance = P(0, 3);  // clear of the cage: room to look back at the lift

    auto mech = [&](RaidSite::Kind k, float x, float z, float r, int boss) { d.sites.push_back({k, P(x, z), r, boss}); };
    const Vec2 VALVES[] = {{-18, -4}, {18, -4}, {-13, 12}, {13, 12}};
    for (const Vec2& v : VALVES) mech(RaidSite::CoolantValve, c2.x + v.x, c2.y + v.y, 1.6f, 0);
    mech(RaidSite::ShieldZone, c2.x - 9, c2.y - 14, 2.6f, 0);
    mech(RaidSite::ShieldZone, c2.x + 9, c2.y - 14, 2.6f, 0);
    mech(RaidSite::PurgeVent, 14, 84, 1.6f, -1);
    mech(RaidSite::PurgeVent, c2.x - 21, c2.y + 6, 1.6f, 0);
    mech(RaidSite::PurgeVent, c2.x + 21, c2.y + 6, 1.6f, 0);
    mech(RaidSite::PurgeVent, -18, 175, 1.6f, 1);
    mech(RaidSite::PurgeVent, 18, 175, 1.6f, 1);
    mech(RaidSite::ControlRing, 0, 193, 3.5f, 1);
    mech(RaidSite::ShieldZone, -17, 212, 2.6f, 1);
    mech(RaidSite::ShieldZone, 17, 212, 2.6f, 1);
    mech(RaidSite::PurgeVent, -4.5f, 255.5f, 1.6f, 2);
    mech(RaidSite::PurgeVent, 4.5f, 264.5f, 1.6f, 2);

    // trash: maintenance automatons in the tunnels and the pump gallery, toxic mutants in the chambers, echoes
    // of Atoxic's past in the broken passage
    auto pack = [&](float x, float z, int sec, int look, int warriors, bool brute) {
        PackSpawn p;
        p.pos = P(x, z), p.section = sec, p.look = look;
        for (int w = 0; w < warriors; ++w) p.members.push_back(EnemyKind::Warrior);
        if (brute) p.members.push_back(EnemyKind::Brute);
        d.packs.push_back(p);
    };
    pack(0, 24, 0, 0, rng.intRange(2, 3), false);
    pack(0, 39, 0, 0, 3, true);
    pack(10, 50, 1, 1, 3, false);
    pack(0, 70, 1, 1, rng.intRange(2, 3), false);
    pack(-10, 84, 1, 1, 3, true);
    pack(-5, 159, 3, 0, 3, false);
    pack(5, 159, 3, 0, 2, true);
    pack(0, 230, 4, 3, 3, false);

    // ---------------------------------------------------------------- props (blockout)
    auto prop = [&](PropKind k, Vec3 p, Vec3 size, float yaw = 0, float pitch = 0, int tag = -1) {
        Prop q{k, p, size, yaw, deco.nextU32(), pitch};
        q.tag = tag;
        d.props.push_back(q);
    };
    auto at = [&](float x, float y, float z) { const Vec2 q = P(x, z); return Vec3{q.x, fy + y, q.y}; };
    auto light = [&](Vec3 p, Vec3 c, float r) { d.lights.push_back({p, c, r, true}); };
    auto vent = [&](Vec3 p, Vec3 dir, float r, Vec3 c = {0.9f, 0.9f, 0.88f}) { d.vents.push_back({p, normalize(dir), r, c, true}); };
    // light colours (linear HDR): warm gas lamps against the green reactor, the purple control ring, blue-white arcs
    const Vec3 LAMP{2.6f, 1.7f, 0.8f}, FLAME{3.2f, 1.25f, 0.35f}, REACTOR{0.5f, 3.2f, 0.9f}, TOXIC{0.6f, 2.2f, 0.4f}, RING{1.9f, 0.5f, 2.8f}, ARC{1.6f, 2.2f, 3.4f};
    const Vec3 TOXIC_STEAM{0.55f, 0.95f, 0.45f};
    auto gasLamp = [&](Vec3 p, Vec2 in) {
        prop(PropKind::GasLamp, p, {0.35f, 0.5f, 0.35f}, std::atan2(in.x, in.y));
        light(p + Vec3{in.x, 0, in.y} * 0.4f, LAMP, 8.0f);
    };

    // ---- walls, rails, lintels, floors and ceilings from the room union
    auto inside = [&](float x, float z, float& hOut, bool& pool) {
        bool any = false;
        hOut = 0;
        pool = true;
        for (const Room& o : rooms)
            if (o.r.contains(x, z, -0.01f)) {
                any = true;
                hOut = std::max(hOut, o.height);
                pool = pool && o.kind == RoomKind::Pool;
            }
        return any;
    };
    for (size_t i = 0; i < rooms.size(); ++i) {
        const Room& room = rooms[i];
        const Rect& r = room.r;
        const Vec2 c = r.center();
        const float H = room.height;
        const bool isPool = room.kind == RoomKind::Pool;
        const float bottom = isPool ? fy - 1.7f : room.segment >= 0 ? fy - 8.5f : fy - 0.05f;
        const PropKind wallKind = room.section >= 2 ? PropKind::IronWall : PropKind::Wall;
        for (int e = 0; e < 4; ++e) {
            const bool alongX = e < 2;
            const float t0 = alongX ? r.x0 : r.z0, t1 = alongX ? r.x1 : r.z1;
            const float line = e == 0 ? r.z0 - WALL_T / 2 : e == 1 ? r.z1 + WALL_T / 2 : e == 2 ? r.x0 - WALL_T / 2 : r.x1 + WALL_T / 2;
            const float outOff = e == 0 ? r.z0 - 0.3f : e == 1 ? r.z1 + 0.3f : e == 2 ? r.x0 - 0.3f : r.x1 + 0.3f;
            // classify 0.5 m samples: 0 open, 1 wall, 2 lintel over a lower doorway, 3 rail along a pool
            int runCls = -1;
            float runStart = t0, runH = 0;
            auto flush = [&](float runEnd) {
                if (runCls <= 0 || runEnd - runStart < 0.05f) return;
                float a = runStart, b = runEnd;
                if (runCls == 1) {  // close the corners
                    if (a <= t0 + 0.01f) a -= WALL_T;
                    if (b >= t1 - 0.01f) b += WALL_T;
                }
                const float mid = (a + b) * 0.5f, len = b - a;
                if (runCls == 3) {
                    const float edge = alongX ? (e == 0 ? r.z0 + 0.1f : r.z1 - 0.1f) : (e == 2 ? r.x0 + 0.1f : r.x1 - 0.1f);
                    const Vec3 p = alongX ? Vec3{mid, fy, edge} : Vec3{edge, fy, mid};
                    prop(PropKind::Rail, p, {0.06f, 1.0f, len}, alongX ? PI / 2 : 0.0f);
                    return;
                }
                const float y0 = runCls == 2 ? fy + runH : bottom;
                const Vec3 p = alongX ? Vec3{mid, y0, line} : Vec3{line, y0, mid};
                const Vec3 size = alongX ? Vec3{len, fy + H + SLAB - y0, WALL_T} : Vec3{WALL_T, fy + H + SLAB - y0, len};
                prop(wallKind, p, size);
            };
            for (float t = t0; t < t1 - 1e-3f; t += 0.5f) {
                const float tm = std::min(t + 0.25f, t1 - 0.01f);
                float hOut;
                bool pool;
                const bool any = alongX ? inside(tm, outOff, hOut, pool) : inside(outOff, tm, hOut, pool);
                int cls;
                if (!any) cls = 1;
                else if (pool && !isPool) cls = 3;
                else if (isPool || hOut >= H - 0.05f) cls = 0;
                else cls = 2;
                if (cls != runCls || (cls == 2 && std::abs(hOut - runH) > 0.01f)) {
                    flush(t);
                    runCls = cls, runStart = t, runH = hOut;
                }
            }
            flush(t1);
        }
        // floor: slabs, toxic liquid in pools, destructible platform pieces over the abyss
        if (isPool) {
            prop(PropKind::Floor, {c.x, fy - 1.7f - SLAB, c.y}, {r.width(), SLAB, r.depth()});
            prop(PropKind::ToxicPool, {c.x, fy - 0.55f, c.y}, {r.width(), 0.1f, r.depth()});
            for (float t : {-0.3f, 0.0f, 0.3f}) {
                light({c.x, fy + 1.2f, c.y + t * r.depth()}, TOXIC, 9.0f);
                vent({c.x + float(deco.range(-0.3, 0.3)) * r.width(), fy - 0.4f, c.y + t * r.depth()}, {0, 1, 0}, 0.9f, TOXIC_STEAM);
            }
        } else if (room.segment >= 0) {
            prop(PropKind::PlatformTile, {c.x, fy - SLAB, c.y}, {r.width() - 0.12f, SLAB, r.depth() - 0.12f}, 0, 0, room.segment);
            prop(PropKind::Floor, {c.x, fy - 8.5f - SLAB, c.y}, {r.width(), SLAB, r.depth()});  // the abyss floor far below
            prop(PropKind::ToxicPool, {c.x, fy - 8.0f, c.y}, {r.width(), 0.1f, r.depth()});
        } else {
            prop(PropKind::Floor, {c.x, fy - SLAB, c.y}, {r.width() + 2 * WALL_T, SLAB, r.depth() + 2 * WALL_T});
        }
        bool contained = false;  // catwalks inside a pool share the pool's ceiling
        for (size_t j = 0; j < rooms.size() && !contained; ++j)
            contained = j != i && rooms[j].r.contains(r.x0, r.z0, -0.01f) && rooms[j].r.contains(r.x1, r.z1, -0.01f) && rooms[j].height >= H;
        if (!contained) prop(PropKind::Ceiling, {c.x, fy + H, c.y}, {r.width() + 2 * WALL_T, SLAB, r.depth() + 2 * WALL_T});
    }

    // ---- 1 Eingang - Die Wartungstunnel
    prop(PropKind::LiftCage, at(0, 0, -5.7f), {3.2f, 3.6f, 2.6f});
    light(at(0, 3.3f, -5.7f), LAMP, 8.0f);
    for (int k = 0; k < 2; ++k) {
        const Vec3 p = at(k ? 6.5f : -6.5f, 0, -4.5f);
        prop(PropKind::Brazier, p, {0.9f, 1.1f, 0.9f});
        light(p + Vec3{0, 1.4f, 0}, FLAME, 9.0f);
        gasLamp(at(k ? 8.85f : -8.85f, 3.0f, 2.0f), {k ? -1.0f : 1.0f, 0});
    }
    prop(PropKind::Track, at(0, 0, 27), {1.4f, 0.15f, 40.0f});
    for (float z = 10; z < 47; z += 6) {
        for (int k = 0; k < 2; ++k) gasLamp(at(k ? 3.85f : -3.85f, 3.2f, z + (k ? 3.0f : 0.0f)), {k ? -1.0f : 1.0f, 0});
        if (deco.chance(0.4)) {
            prop(PropKind::Grating, at(2.6f, 0, z + 1.5f), {1.2f, 0.03f, 1.2f});
            vent(at(2.6f, 0.05f, z + 1.5f), {0, 1, 0}, 0.7f);
        }
    }
    for (int k = 0; k < 2; ++k) prop(PropKind::Pipe, at(k ? 3.7f : -3.7f, 4.6f, 7.2f), {0.3f, 0.3f, 39.6f}, 0);

    // ---- 2 Die Giftkammern
    for (float x : {-15.0f, -5.0f, 5.0f, 15.0f}) {
        gasLamp(at(x, 3.2f, 47.15f), {0, 1});
        gasLamp(at(x, 3.2f, 86.85f), {0, -1});
    }
    for (float z : {58.0f, 66.0f, 76.0f}) prop(PropKind::Pipe, at(-20, 7.0f, z), {0.45f, 0.45f, 40.0f}, PI / 2);

    // ---- 3 Der Reaktor-Kern: core, four reactor columns, three gallery tiers, valves, shields, vents
    prop(PropKind::ReactorColumn, at(c2.x, 0, c2.y + 14), {5.0f, 20.0f, 5.0f});
    light(at(c2.x, 3.0f, c2.y + 10.5f), REACTOR * 1.6f, 16.0f);
    light(at(c2.x, 12.0f, c2.y + 10.5f), REACTOR, 14.0f);
    for (int k = 0; k < 4; ++k) {
        const float sx = k & 1 ? 1.0f : -1.0f, sz = k & 2 ? 1.0f : -1.0f;
        prop(PropKind::ReactorColumn, at(c2.x + sx * 10.6f, 0, c2.y + sz * 10.6f), {2.2f, 20.0f, 2.2f});
        light(at(c2.x + sx * 9.0f, 3.0f, c2.y + sz * 9.0f), REACTOR, 10.0f);
    }
    for (float h : {6.0f, 11.0f, 16.0f}) prop(PropKind::Gallery, at(c2.x, h, c2.y), {24.5f, 0.3f, 2.2f});
    for (int k = 0; k < 12; ++k) {
        const float a = float(k) / 12.0f * 2 * PI + 0.26f;
        const Vec2 in{-std::cos(a), -std::sin(a)};
        gasLamp(at(c2.x + std::cos(a) * 22.0f, 5.4f, c2.y + std::sin(a) * 22.0f), in);
    }

    // ---- 4 Die Steuerplattformen
    for (int k = 0; k < 2; ++k) {
        const Vec3 p = at(k ? 8.0f : -8.0f, 0, 154.5f);
        prop(PropKind::Brazier, p, {0.9f, 1.1f, 0.9f});
        light(p + Vec3{0, 1.4f, 0}, FLAME, 9.0f);
        prop(PropKind::Scrap, at(k ? 8.0f : -8.0f, 0, 163.5f), {1.2f, 0.9f, 1.4f}, float(deco.range(0, 2 * PI)));
    }
    for (float x : {-15.0f, -5.0f, 5.0f, 15.0f}) {
        gasLamp(at(x, 3.2f, 172.15f), {0, 1});
        gasLamp(at(x, 3.2f, 215.85f), {0, -1});
    }
    prop(PropKind::ControlRing, at(0, 0, 193), {7.0f, 0.04f, 7.0f});
    light(at(0, 1.0f, 193), RING, 9.0f);
    for (float x : {-20.0f, 20.0f}) {  // reactor glow from the abyss
        light(at(x * 0.5f, -5.0f, 185), REACTOR, 14.0f);
        light(at(x * 0.5f, -5.0f, 201), REACTOR, 14.0f);
    }

    // ---- 5 Der Zusammenbruch
    for (int k = 0; k < 3; ++k)
        prop(PropKind::Scrap, at(float(deco.range(-6, 6)), 0, 226.0f + float(k) * 4.0f), {float(deco.range(0.8, 1.4)), float(deco.range(0.6, 1.1)), 1.2f},
             float(deco.range(0, 2 * PI)));
    for (int k = 0; k < 4; ++k) {
        const float sx = k & 1 ? 1.0f : -1.0f, z = k & 2 ? 276.5f : 243.5f;
        prop(PropKind::ArcPylon, at(sx * 16.5f, 0, z), {0.8f, 7.0f, 0.8f});
        light(at(sx * 16.0f, 6.5f, z), ARC, 11.0f);
    }
    light(at(0, -5.0f, 260), REACTOR * 0.7f, 18.0f);

    // ---- mechanic spots
    int valve = 0, ventIdx = 0;
    for (const RaidSite& s : d.sites) {
        const Vec3 p{s.pos.x, fy, s.pos.y};
        switch (s.kind) {
            case RaidSite::CoolantValve:
                prop(PropKind::CoolantValve, p, {s.radius * 2, 1.2f, s.radius * 2}, 0, 0, valve++);
                light(p + Vec3{0, 1.6f, 0}, Vec3{0.6f, 1.6f, 2.6f}, 5.0f);
                break;
            case RaidSite::ShieldZone: prop(PropKind::ShieldZone, p, {s.radius * 2, 3.0f, s.radius * 2}); break;
            case RaidSite::PurgeVent:
                prop(PropKind::PurgeVent, p, {s.radius * 1.4f, 0.4f, s.radius * 1.4f}, 0, 0, ventIdx++);
                vent(p + Vec3{0, 0.4f, 0}, {0, 1, 0}, 0.8f);
                break;
            case RaidSite::ControlRing: break;  // the ring prop above
        }
    }
    // ---- seals: steam curtains in the doorways of the boss halls (tag = 2 * site + exit)
    for (size_t k = 0; k < d.bossSites.size(); ++k)
        for (int ex = 0; ex < 2; ++ex) {
            const Rect& sr = ex ? d.bossSites[k].exit : d.bossSites[k].entry;
            if (sr.width() <= 0) continue;
            const Vec2 sc = sr.center();
            prop(PropKind::Seal, {sc.x, fy, sc.y}, {sr.width(), DOOR_H, sr.depth()}, 0, 0, int(k) * 2 + ex);
        }

    // the lift headframe in the open world
    d.portal = {best.x + liftLocal.x, best.y + liftLocal.y};
    d.portalYaw = liftYaw;  // only the surface headframe turns; the shaft below is a vertical cut
    const Vec2 gate{std::sin(liftYaw), std::cos(liftYaw)}, stack = liftStackOffset(liftYaw);
    const float g = hf.height(d.portal.x, d.portal.y);
    prop(PropKind::Lift, {d.portal.x, g - 0.3f, d.portal.y}, {4.2f, 9.0f, 4.2f}, d.portalYaw);
    d.lights.push_back({{d.portal.x + gate.x * 2.3f, g + 3.4f, d.portal.y + gate.y * 2.3f}, LAMP, 9.0f, false});
    d.vents.push_back({{d.portal.x + stack.x, g + 9.2f, d.portal.y + stack.y}, {0, 1, 0}, 0.8f, {0.9f, 0.9f, 0.88f}, false});
    d.buildIndex();
    return d;
}

}  // namespace game
