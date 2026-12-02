#include "game/content/city.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <queue>

#include "engine/core/rng.hpp"
#include "engine/world/mesh_collision.hpp"
#include "game/content/city_layouts.hpp"
#include "game/content/maps.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float AUTHORED_STEP_UP = 1.35f;
constexpr float RING_W = 10.0f;    // ring street inside the wall
constexpr float AVENUE_W = 17.0f;  // 11 m roadway with tram rails + 3 m sidewalks
constexpr float STREET_W = 11.0f;  // 6 m roadway + 2.5 m sidewalks
constexpr float LANE_W = 6.0f;
constexpr float NAV_INSET = 1.2f;  // sidewalk walking line, metres from the block edge

float rnd01(uint32_t h) { return float(h >> 8) * (1.0f / 16777216.0f); }

struct Line {
    float pos, width;
    StreetKind kind;
};

/** Street centre lines across [lo, hi] (inner wall faces): ring streets at both ends, an avenue near `centre`. */
std::vector<Line> makeLines(float lo, float hi, float centre, Rng& rng) {
    std::vector<Line> lines;
    const float av = centre + float(rng.range(-10, 10));
    auto fill = [&](float a, float b) {  // street-free span [a, b] between two street edges
        const float L = b - a;
        const int n = std::max(1, int(std::lround((L + STREET_W) / (58.0f + STREET_W))));
        std::vector<float> w(static_cast<size_t>(n));
        float sum = 0;
        for (float& x : w) sum += (x = float(rng.range(0.82, 1.18)));
        const float scale = (L - float(n - 1) * STREET_W) / sum;
        float p = a;
        for (int i = 0; i + 1 < n; ++i) {
            p += w[size_t(i)] * scale;
            lines.push_back({p + STREET_W / 2, STREET_W, StreetKind::Street});
            p += STREET_W;
        }
    };
    lines.push_back({lo + RING_W / 2, RING_W, StreetKind::Ring});
    fill(lo + RING_W, av - AVENUE_W / 2);
    lines.push_back({av, AVENUE_W, StreetKind::Avenue});
    fill(av + AVENUE_W / 2, hi - RING_W);
    lines.push_back({hi - RING_W / 2, RING_W, StreetKind::Ring});
    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.pos < b.pos; });
    return lines;
}

/** Splits `len` into pieces between minL and maxL (random, deterministic). */
std::vector<float> splitLength(float len, float minL, float maxL, Rng& rng) {
    std::vector<float> out;
    float left = len;
    while (left > maxL) {
        float l = float(rng.range(minL, maxL));
        if (left - l < minL) l = left / 2;
        out.push_back(l);
        left -= l;
    }
    out.push_back(left);
    return out;
}

float sideLen(const Rect& r, int side) { return side % 2 == 0 ? r.width() : r.depth(); }

}  // namespace

// ===================================================================== queries

void CityPlan::buildGrid() {
    const float x0 = bounds.x0 - 128, z0 = bounds.z0 - 128;
    gridW = int(std::ceil((bounds.width() + 256) / CELL));
    gridH = int(std::ceil((bounds.depth() + 256) / CELL));
    gridBuildings.assign(size_t(gridW * gridH), {});
    gridProps.assign(size_t(gridW * gridH), {});
    auto insert = [&](std::vector<std::vector<int>>& g, Rect r, int id) {
        const int cx0 = std::max(0, int((r.x0 - 3 - x0) / CELL)), cx1 = std::min(gridW - 1, int((r.x1 + 3 - x0) / CELL));
        const int cz0 = std::max(0, int((r.z0 - 3 - z0) / CELL)), cz1 = std::min(gridH - 1, int((r.z1 + 3 - z0) / CELL));
        for (int z = cz0; z <= cz1; ++z)
            for (int x = cx0; x <= cx1; ++x) g[size_t(z * gridW + x)].push_back(id);
    };
    for (size_t i = 0; i < buildings.size(); ++i) insert(gridBuildings, buildings[i].r, int(i));
    for (size_t i = 0; i < walls.size(); ++i) insert(gridBuildings, walls[i], -1 - int(i));
    for (size_t i = 0; i < props.size(); ++i) {
        const CityProp& p = props[i];
        if (p.radius <= 0) continue;
        insert(gridProps, {p.pos.x - p.radius, p.pos.z - p.radius, p.pos.x + p.radius, p.pos.z + p.radius}, int(i));
    }
}

namespace {
int cellOf(const CityPlan& p, float x, float z) {
    const int cx = int(std::floor((x - (p.bounds.x0 - 128)) / CityPlan::CELL)), cz = int(std::floor((z - (p.bounds.z0 - 128)) / CityPlan::CELL));
    if (cx < 0 || cz < 0 || cx >= p.gridW || cz >= p.gridH) return -1;
    return cz * p.gridW + cx;
}

constexpr float LAMP_RADIUS_MAX = 5.5f, LAMP_RADIUS_SPILL = 1.0f;

bool buildingBlocksAt(const CityPlan& p, size_t id, float x, float z, float localY, float margin) {
    if (!HOUSES_WALKABLE || id >= p.interiors.size() || !p.interiors[id].walkable()) return true;
    return p.interiors[id].blockedAt(x, z, localY, margin);
}

float roomLampRadius(const BuildingInterior& in, const Furniture& lamp) {
    const int room = in.roomAt(lamp.pos.x, lamp.pos.z);
    if (room < 0) return LAMP_RADIUS_MAX;
    const Rect& r = in.rooms[size_t(room)].r;
    return std::min(LAMP_RADIUS_MAX, 0.5f * std::hypot(r.width(), r.depth()) + LAMP_RADIUS_SPILL);
}
}  // namespace

float CityPlan::groundAt(float x, float z) const {
    if (authoredGround) {
        float y = groundY;
        authoredGround->groundHeight(x, z, NO_HEIGHT, 0.0f, y);
        return y;
    }
    return mm::Heightfield::evalPlateau(plateau, x, z);
}

bool CityPlan::blocked(float x, float z, float margin) const {
    return blockedAt(x, z, groundAt(x, z), margin);
}

bool CityPlan::blockedAt(float x, float z, float worldY, float margin) const {
    const int c = cellOf(*this, x, z);
    if (c < 0) return false;
    if (margin > 3.0f) {
        for (size_t i = 0; i < buildings.size(); ++i) {
            const float localY = worldY - buildings[i].baseY;
            if (buildings[i].r.contains(x, z, -margin) && buildingBlocksAt(*this, i, x, z, localY, margin)) return true;
        }
        for (const Rect& w : walls)
            if (w.contains(x, z, -margin)) return true;
        return false;
    }
    for (int id : gridBuildings[size_t(c)]) {
        const Rect& r = id >= 0 ? buildings[size_t(id)].r : walls[size_t(-1 - id)];
        if (!r.contains(x, z, -margin)) continue;
        const float localY = id >= 0 ? worldY - buildings[size_t(id)].baseY : 0.0f;
        if (id < 0 || buildingBlocksAt(*this, size_t(id), x, z, localY, margin)) return true;
    }
    return false;
}

bool CityPlan::stoopHeight(float x, float z, float& outY) const {
    const int c = cellOf(*this, x, z);
    if (c < 0) return false;
    for (int id : gridBuildings[size_t(c)]) {
        if (id < 0 || size_t(id) >= interiors.size()) continue;
        const BuildingInterior& in = interiors[size_t(id)];
        if (!in.walkable()) continue;
        const float doorFloor = buildings[size_t(id)].baseY + in.floorY;
        const float streetY = groundAt(x, z);
        if (doorFloor <= streetY + 0.04f) continue;
        for (const InteriorDoor& d : in.doors) {
            if (!d.exterior) continue;
            const float along = (x - d.pos.x) * d.normal.x + (z - d.pos.y) * d.normal.y;
            const float side = std::abs((x - d.pos.x) * (-d.normal.y) + (z - d.pos.y) * d.normal.x);
            if (along >= -0.3f && along <= 1.6f && side <= d.width * 0.55f) {
                const float t = std::clamp(along / 1.6f, 0.0f, 1.0f);
                outY = doorFloor * (1.0f - t) + streetY * t;
                return true;
            }
        }
    }
    return false;
}

float CityPlan::floorHeight(float x, float z, float currentWorldY) const {
    if (authoredGround) {
        float y = currentWorldY;
        authoredGround->groundHeight(x, z, currentWorldY, AUTHORED_STEP_UP, y);
        return y;
    }
    if (const int id = buildingAt(x, z); id >= 0 && size_t(id) < interiors.size() && interiors[size_t(id)].walkable()) {
        const float base = buildings[size_t(id)].baseY;
        return base + interiors[size_t(id)].floorHeight(x, z, currentWorldY - base);
    }
    float sy = 0.0f;
    if (stoopHeight(x, z, sy)) return sy;
    return groundAt(x, z);
}

bool CityPlan::onStairs(float x, float z) const {
    if (const BuildingInterior* in = interiorAt(x, z))
        if (in->onStairs(x, z)) return true;
    float sy = 0.0f;
    return stoopHeight(x, z, sy);
}

const BuildingInterior* CityPlan::interiorAt(float x, float z) const {
    const int id = buildingAt(x, z);
    if (id < 0 || size_t(id) >= interiors.size()) return nullptr;
    const BuildingInterior& in = interiors[size_t(id)];
    return in.inner.contains(x, z) ? &in : nullptr;
}

float CityPlan::blockedTop(float x, float z, float margin) const {
    const int c = cellOf(*this, x, z);
    if (c < 0) return 0;
    float top = 0;
    for (int id : gridBuildings[size_t(c)]) {
        if (id < 0) {
            if (walls[size_t(-1 - id)].contains(x, z, -margin)) top = std::max(top, groundAt(x, z) - groundY + WALL_HEIGHT + 0.6f);
            continue;
        }
        const CityBuilding& b = buildings[size_t(id)];
        if (b.r.contains(x, z, -margin)) {
            const float off = b.baseY - groundY;
            top = std::max(top, off + b.height + roofRise(b) + 2.5f);
            if (b.tower > 0) top = std::max(top, off + b.height + b.tower + towerWidth(b) * SPIRE_RISE);
            else if (b.spire) top = std::max(top, off + b.height + roofRise(b) + spireWidth(b) * SPIRE_RISE);
        }
    }
    return top;
}

void CityPlan::buildReach() {
    const float x0 = bounds.x0 - REACH_PAD, z0 = bounds.z0 - REACH_PAD;
    reachW = int(std::ceil((bounds.width() + 2 * REACH_PAD) / REACH_CELL));
    reachH = int(std::ceil((bounds.depth() + 2 * REACH_PAD) / REACH_CELL));
    reach.assign(size_t(reachW * reachH), 0);
    std::vector<uint8_t> free(reach.size(), 0);
    std::vector<Collider> near;
    for (int j = 0; j < reachH; ++j)
        for (int i = 0; i < reachW; ++i) {
            const float x = x0 + (float(i) + 0.5f) * REACH_CELL, z = z0 + (float(j) + 0.5f) * REACH_CELL;
            if (blocked(x, z, ACTOR_MARGIN)) continue;
            near.clear();
            colliders(x, z, ACTOR_MARGIN, near);
            bool hit = false;
            for (const Collider& c : near) hit = hit || length(Vec2{x - c.x, z - c.z}) < c.radius + ACTOR_MARGIN;
            free[size_t(j * reachW + i)] = hit ? 0 : 1;
        }
    // flood fill (4-neighbourhood) from the free cell nearest to the spawn
    int start = -1;
    float bestD = 1e9f;
    for (int j = 0; j < reachH; ++j)
        for (int i = 0; i < reachW; ++i) {
            if (!free[size_t(j * reachW + i)]) continue;
            const float d = length(Vec2{x0 + (float(i) + 0.5f) * REACH_CELL - spawn.x, z0 + (float(j) + 0.5f) * REACH_CELL - spawn.y});
            if (d < bestD) bestD = d, start = j * reachW + i;
        }
    if (start < 0) return;
    std::vector<int> stack{start};
    reach[size_t(start)] = 1;
    while (!stack.empty()) {
        const int c = stack.back();
        stack.pop_back();
        const int i = c % reachW, j = c / reachW;
        const int nb[4][2] = {{i - 1, j}, {i + 1, j}, {i, j - 1}, {i, j + 1}};
        for (const auto& n : nb) {
            if (n[0] < 0 || n[1] < 0 || n[0] >= reachW || n[1] >= reachH) continue;
            const size_t k = size_t(n[1] * reachW + n[0]);
            if (free[k] && !reach[k]) reach[k] = 1, stack.push_back(int(k));
        }
    }
}

bool CityPlan::reachable(float x, float z) const {
    const int i = int(std::floor((x - (bounds.x0 - REACH_PAD)) / REACH_CELL)), j = int(std::floor((z - (bounds.z0 - REACH_PAD)) / REACH_CELL));
    if (i < 0 || j < 0 || i >= reachW || j >= reachH) return true;  // open country outside the district
    return reach[size_t(j * reachW + i)] != 0;
}

int CityPlan::buildingAt(float x, float z) const {
    const int c = cellOf(*this, x, z);
    if (c < 0) return -1;
    for (int id : gridBuildings[size_t(c)])
        if (id >= 0 && buildings[size_t(id)].r.contains(x, z)) return id;
    return -1;
}

bool CityPlan::onStreet(float x, float z) const {
    if (plaza.contains(x, z)) return true;
    for (const CityStreet& s : streets)
        if (s.r.contains(x, z)) return true;
    return false;
}

void CityPlan::colliders(float x, float z, float radius, std::vector<Collider>& out) const {
    auto test = [&](const CityProp& p) {
        if (p.radius > 0 && std::abs(p.pos.x - x) < radius + p.radius && std::abs(p.pos.z - z) < radius + p.radius) out.push_back({p.pos.x, p.pos.z, p.radius});
    };
    const int c = cellOf(*this, x, z);
    if (c < 0) return;
    if (radius > 3.0f) {
        for (const CityProp& p : props) test(p);
        return;
    }
    for (int id : gridProps[size_t(c)]) test(props[size_t(id)]);
}

// ===================================================================== facade layout

float spireWidth(const CityBuilding& b) { return std::clamp(std::min(b.r.width(), b.r.depth()) * 0.32f, 2.4f, 4.5f); }
float towerWidth(const CityBuilding& b) { return std::clamp(std::min(b.r.width(), b.r.depth()) * 0.5f, 5.0f, 7.5f); }

float roofRise(const CityBuilding& b) {
    switch (b.roof) {
        case RoofKind::Mansard: return 4.2f;
        case RoofKind::Gable: return std::min(b.ridgeAlongX ? b.r.depth() : b.r.width(), 16.0f) * 0.32f;
        case RoofKind::Sawtooth: return 3.2f;
        default: return 1.1f;  // parapet
    }
}

std::vector<FacadeSide> facadeSides(const CityPlan& plan, int index) {
    const CityBuilding& b = plan.buildings[size_t(index)];
    const Rect& r = b.r;
    std::vector<FacadeSide> sides;
    for (int s = 0; s < 4; ++s) {
        FacadeSide f;
        f.side = s;
        switch (s) {
            case 0: f.origin = {r.x1, r.z0}, f.along = {-1, 0}, f.normal = {0, -1}, f.yaw = PI; break;
            case 1: f.origin = {r.x1, r.z1}, f.along = {0, -1}, f.normal = {1, 0}, f.yaw = PI / 2; break;
            case 2: f.origin = {r.x0, r.z1}, f.along = {1, 0}, f.normal = {0, 1}, f.yaw = 0; break;
            default: f.origin = {r.x0, r.z0}, f.along = {0, 1}, f.normal = {-1, 0}, f.yaw = -PI / 2; break;
        }
        f.length = sideLen(r, s);
        f.street = (b.street >> s) & 1;
        // neighbours sharing this side: the part of the wall below their height is hidden (party wall)
        float coveredLen = 0, coveredH = 1e9f;
        for (size_t j = 0; j < plan.buildings.size(); ++j) {
            if (int(j) == index) continue;
            const Rect& o = plan.buildings[j].r;
            constexpr float E = 0.05f;
            float ov = 0;
            if (s == 0 && std::abs(o.z1 - r.z0) < E) ov = std::min(o.x1, r.x1) - std::max(o.x0, r.x0);
            if (s == 2 && std::abs(o.z0 - r.z1) < E) ov = std::min(o.x1, r.x1) - std::max(o.x0, r.x0);
            if (s == 1 && std::abs(o.x0 - r.x1) < E) ov = std::min(o.z1, r.z1) - std::max(o.z0, r.z0);
            if (s == 3 && std::abs(o.x1 - r.x0) < E) ov = std::min(o.z1, r.z1) - std::max(o.z0, r.z0);
            if (ov > 0.5f) {
                coveredLen += ov;
                coveredH = std::min(coveredH, std::max(0.0f, plan.buildings[j].baseY + plan.buildings[j].height - b.baseY));
            }
        }
        f.covered = coveredLen >= f.length * 0.9f ? coveredH : 0.0f;
        if (f.covered >= b.height - 0.01f) continue;  // fully hidden
        const float target = b.kind == BuildingKind::Factory ? 6.0f : 3.4f;
        f.bays = std::max(1, int(std::lround(f.length / target)));
        f.bayWidth = f.length / float(f.bays);
        sides.push_back(f);
    }
    return sides;
}

Bay bayKind(const CityBuilding& b, const FacadeSide& f, int storey, int bay) {
    const uint32_t h = hash3(b.seed ^ 0xbadu, f.side, storey, bay);
    if (b.kind == BuildingKind::Factory) {
        if ((f.side == 0 || f.side == 2) && bay == f.bays / 2) return Bay::FactoryGate;
        return Bay::FactoryWindow;
    }
    if (storeyBase(storey) < f.covered) return Bay::Blank;  // firewall above a lower neighbour
    if (storey == 0) {
        // every house gets a way in: courtyard / back doors, and always one per side of a house without a street front
        if (!f.street) return (h % 7 == 0 || (b.street == 0 && bay == int(hash2(b.seed, f.side, 78) % uint32_t(f.bays)))) ? Bay::Door : Bay::GroundWindow;
        const int door = int(hash2(b.seed, f.side, 77) % uint32_t(f.bays));
        if (bay == door) return Bay::Door;
        if (f.bays >= 4 && (b.seed % 4) == 0 && bay == (door + f.bays / 2) % f.bays) return Bay::Arch;
        return rnd01(h) < (f.bays <= 2 ? 0.75f : 0.6f) ? Bay::Shop : Bay::GroundWindow;
    }
    if (f.bays >= 5 && (bay == 0 || bay == f.bays - 1) && (b.seed % 3) == 0) return Bay::Blank;  // solid end bays
    if (f.street && storey <= 2 && f.bays >= 3 && rnd01(hash2(b.seed, f.side, storey)) < 0.45f) {
        const int c = f.bays / 2;
        if (bay == c || (f.bays >= 6 && (bay == 1 || bay == f.bays - 2))) return Bay::Balcony;
    }
    if (!f.street) return Bay::Window;
    switch (b.style) {
        case 1: return Bay::WindowArch;
        case 2: return Bay::WindowPair;
        case 3: return storey == b.storeys - 1 ? Bay::WindowArch : Bay::Window;
        default: return Bay::Window;
    }
}

bool windowLit(const CityBuilding& b, int side, int storey, int bay) {
    return hash3(b.seed ^ 0x117u, side, storey, bay) % 100u < (storey == 0 ? 32u : 18u);
}

std::vector<Vec3> buildingChimneys(const CityPlan& plan, const CityBuilding& b) {
    (void)plan;
    std::vector<Vec3> tops;
    if (b.kind != BuildingKind::Tenement || b.roof == RoofKind::Dome) return tops;
    const float top = b.baseY + b.height + roofRise(b) + 1.3f;
    const Vec2 c = b.r.center();
    for (int k = 0; k < b.chimneys; ++k) {
        const float t = b.chimneys == 1 ? 0.0f : (k == 0 ? -1.0f : 1.0f);
        // stacks stand on the party walls (ends of the ridge)
        if (b.ridgeAlongX) tops.push_back({c.x + t * (b.r.width() / 2 - 0.7f), top, c.y});
        else tops.push_back({c.x, top, c.y + t * (b.r.depth() / 2 - 0.7f)});
    }
    return tops;
}

// ===================================================================== plan

CityPlan planCity(const Heightfield& hfIn, uint32_t seed, Vec2 near, const CityStyle& style) {
    CityPlan p;
    const MapId id = style.theme >= 0 && style.theme < int(MapId::Count) - 1 ? MapId(style.theme) : MapId::Innenstadt;
    if (loadHandPlacedCity(id, hfIn, seed, near, style.openGates, p)) return p;
    p.seed = seed;
    p.theme = style.theme;
    Rng rng(seed ^ 0xc17du);
    Heightfield hf = hfIn;
    hf.plateau = {};

    const float size = style.size;
    const float half = size / 2 + CityPlan::WALL;
    constexpr float MAX_GROUND = 55.0f;
    Vec2 best = near, fallback = near;
    float bestScore = 1e9f, bestY = 6, fallbackWet = 2, fallbackY = 6;
    std::vector<float> siteH;
    auto evaluate = [&](Vec2 c, float dist) {
        siteH.clear();
        int wet = 0, total = 0;
        const bool needWet = bestScore >= 1e9f;  // only the fallback needs the full wet fraction
        for (float z = -half - 20; z <= half + 20; z += 22)
            for (float x = -half - 20; x <= half + 20; x += 22) {
                const float h = hf.naturalHeight(c.x + x, c.y + z, 6);
                ++total;
                if (h < 3.0f) {
                    ++wet;
                    if (!needWet) return;
                    continue;
                }
                siteH.push_back(h);
            }
        std::sort(siteH.begin(), siteH.end());
        const float p50 = siteH.empty() ? 0.0f : siteH[siteH.size() / 2];
        if (wet > 0 || p50 > MAX_GROUND) {
            const float frac = float(wet) / float(total) + (p50 > MAX_GROUND ? 1.0f : 0.0f);
            if (frac < fallbackWet) fallbackWet = frac, fallback = c, fallbackY = std::min(p50, MAX_GROUND);
            return;
        }
        const float p10 = siteH[siteH.size() / 10], p90 = siteH[siteH.size() * 9 / 10];
        const float score = (p90 - p10) + dist * 0.02f + std::max(0.0f, p50 - 40.0f) * 0.2f;
        if (score < bestScore) bestScore = score, best = c, bestY = p50;
    };
    for (int gz = -9; gz <= 9; ++gz)  // 40 m grid near `near`
        for (int gx = -9; gx <= 9; ++gx) {
            const Vec2 c{near.x + float(gx) * 40.0f, near.y + float(gz) * 40.0f};
            if (length(c - near) <= 380.0f) evaluate(c, length(c - near));
        }
    for (float r = 440.0f; r <= 2000.0f; r += 80.0f) {  // no dry site nearby: rings 80 m apart
        if (bestScore < 1e9f) break;                     // the first ring with a dry site wins
        const int n = int(std::ceil(2 * PI * r / 80.0f));
        for (int k = 0; k < n; ++k) {
            const float a = float(k) / float(n) * 2 * PI;
            evaluate({near.x + std::cos(a) * r, near.y + std::sin(a) * r}, r);
        }
    }
    if (bestScore >= 1e9f) best = fallback, bestY = fallbackY;
    p.groundY = style.coastal ? std::clamp(bestY, 3.8f, 4.8f) : std::max(bestY, 6.0f);
    p.bounds = {best.x - half, best.y - half, best.x + half, best.y + half};
    p.inner = {p.bounds.x0 + CityPlan::WALL, p.bounds.z0 + CityPlan::WALL, p.bounds.x1 - CityPlan::WALL, p.bounds.z1 - CityPlan::WALL};
    p.plateau = {p.bounds.x0 - 8, p.bounds.z0 - 8, p.bounds.x1 + 8, p.bounds.z1 + 8, p.groundY, 70.0f};
    hf.plateau = p.plateau;

    // ---------------------------------------------------------------- streets
    const std::vector<Line> lx = makeLines(p.inner.x0, p.inner.x1, best.x, rng);
    const std::vector<Line> lz = makeLines(p.inner.z0, p.inner.z1, best.y, rng);
    for (const Line& l : lx) p.linesX.push_back(l.pos);
    for (const Line& l : lz) p.linesZ.push_back(l.pos);
    auto sidewalkOf = [](StreetKind k) { return k == StreetKind::Avenue ? 3.0f : k == StreetKind::Lane ? 0.0f : 2.5f; };
    for (const Line& l : lx)
        p.streets.push_back({{l.pos - l.width / 2, p.inner.z0, l.pos + l.width / 2, p.inner.z1}, l.kind, false, sidewalkOf(l.kind), l.kind == StreetKind::Avenue});
    for (const Line& l : lz)
        p.streets.push_back({{p.inner.x0, l.pos - l.width / 2, p.inner.x1, l.pos + l.width / 2}, l.kind, true, sidewalkOf(l.kind), l.kind == StreetKind::Avenue});
    int avX = 0, avZ = 0;
    for (size_t i = 0; i < lx.size(); ++i)
        if (lx[i].kind == StreetKind::Avenue) avX = int(i);
    for (size_t i = 0; i < lz.size(); ++i)
        if (lz[i].kind == StreetKind::Avenue) avZ = int(i);

    // ---------------------------------------------------------------- blocks
    struct BlockIdx {
        int i, j;
    };
    std::vector<BlockIdx> idx;
    for (size_t j = 0; j + 1 < lz.size(); ++j)
        for (size_t i = 0; i + 1 < lx.size(); ++i) {
            const Rect r{lx[i].pos + lx[i].width / 2, lz[j].pos + lz[j].width / 2, lx[i + 1].pos - lx[i + 1].width / 2, lz[j + 1].pos - lz[j + 1].width / 2};
            p.blocks.push_back({r, BlockKind::Perimeter});
            idx.push_back({int(i), int(j)});
        }
    const int nbx = int(lx.size()) - 1, nbz = int(lz.size()) - 1;
    auto blockAt = [&](int i, int j) { return j * nbx + i; };
    // plaza: one of the four blocks at the avenue crossing
    const int pq = int(hashU32(seed ^ 0x91a2u) % 4u);
    const int plazaI = avX - 1 + (pq & 1), plazaJ = avZ - 1 + (pq >> 1);
    p.blocks[size_t(blockAt(plazaI, plazaJ))].kind = BlockKind::Plaza;
    p.plaza = p.blocks[size_t(blockAt(plazaI, plazaJ))].r;
    const Vec2 pc = p.plaza.center();
    if (style.theme == 0) {
        p.plateau.mode = 1.0f;
        p.plateau.tierStep = 3.8f;
        p.plateau.tierSpan = 90.0f;
        p.plateau.crossAmp = 1.4f;
        p.plateau.dirX = 0.0f;
        p.plateau.dirZ = 1.0f;
        p.plateau.focusX = pc.x;
        p.plateau.focusZ = pc.y;
    } else if (style.theme == 1) {
        p.plateau.mode = 0.0f;
        p.plateau.tierStep = 3.6f;
        p.plateau.tierSpan = 96.0f;
        p.plateau.crossAmp = 1.4f;
        p.plateau.dirX = 0.7071f;
        p.plateau.dirZ = -0.7071f;
        p.plateau.focusX = p.inner.x0 + 70.0f;
        p.plateau.focusZ = p.inner.z1 - 70.0f;
    } else if (style.theme == 2 || style.coastal) {
        p.plateau.mode = 0.0f;
        p.plateau.tierStep = 4.2f;
        p.plateau.tierSpan = 74.0f;
        p.plateau.crossAmp = 0.9f;
        p.plateau.dirX = 0.0f;
        p.plateau.dirZ = -1.0f;
        p.plateau.focusX = pc.x;
        p.plateau.focusZ = p.inner.z1;
    } else if (style.theme == 3) {
        p.plateau.mode = 2.0f;
        p.plateau.tierStep = 4.0f;
        p.plateau.tierSpan = 90.0f;
        p.plateau.crossAmp = 1.4f;
        p.plateau.dirX = 0.0f;
        p.plateau.dirZ = 1.0f;
        p.plateau.focusX = pc.x;
        p.plateau.focusZ = pc.y;
    } else if (style.theme == 4) {
        p.plateau.mode = 1.0f;
        p.plateau.tierStep = 4.2f;
        p.plateau.tierSpan = 88.0f;
        p.plateau.crossAmp = 1.4f;
        p.plateau.dirX = 0.0f;
        p.plateau.dirZ = 1.0f;
        p.plateau.focusX = pc.x;
        p.plateau.focusZ = pc.y;
    }
    hf.plateau = p.plateau;
    // factories: outer blocks away from the plaza
    std::vector<int> outer;
    for (int j = 0; j < nbz; ++j)
        for (int i = 0; i < nbx; ++i)
            if ((i == 0 || j == 0 || i == nbx - 1 || j == nbz - 1) && std::abs(i - plazaI) + std::abs(j - plazaJ) > 1) outer.push_back(blockAt(i, j));
    for (size_t k = outer.size(); k > 1; --k) std::swap(outer[k - 1], outer[hashU32(seed + uint32_t(k)) % k]);
    const int factories = std::clamp(style.factories, 0, std::max(0, int(outer.size()) - 1));
    for (int k = 0; k < factories; ++k) p.blocks[size_t(outer[size_t(k)])].kind = BlockKind::Factory;
    // the undercity entrance: a yard on the ring-side edge of another outer block
    {
        const int b = outer[size_t(factories)];
        const Rect& r = p.blocks[size_t(b)].r;
        const BlockIdx bi = idx[size_t(b)];
        const float s = 26.0f;
        Vec2 c = r.center();
        float yaw = 0;
        if (bi.j == 0) c.y = r.z0 + s / 2, yaw = PI;
        else if (bi.j == nbz - 1) c.y = r.z1 - s / 2, yaw = 0;
        else if (bi.i == 0) c.x = r.x0 + s / 2, yaw = -PI / 2;
        else c.x = r.x1 - s / 2, yaw = PI / 2;
        p.dungeonSite = {c, yaw, {c.x - s / 2, c.y - s / 2, c.x + s / 2, c.y + s / 2}};
    }
    // lanes split some long perimeter blocks (T-junctions break up the grid)
    for (size_t b = 0, n = p.blocks.size(); b < n; ++b) {
        CityBlock& blk = p.blocks[b];
        if (blk.kind != BlockKind::Perimeter || blk.r.overlaps(p.dungeonSite.area)) continue;
        const uint32_t h = hash2(seed, int(b), 31);
        const bool alongZ = blk.r.width() >= blk.r.depth();  // split across the long side
        const float L = alongZ ? blk.r.width() : blk.r.depth();
        if (L < 64 || rnd01(h) > 0.55f) continue;
        const float at = (alongZ ? blk.r.x0 : blk.r.z0) + L * (0.5f + (rnd01(hashU32(h)) - 0.5f) * 0.25f);
        Rect a = blk.r, c = blk.r, lane = blk.r;
        if (alongZ) a.x1 = at - LANE_W / 2, c.x0 = at + LANE_W / 2, lane.x0 = a.x1, lane.x1 = c.x0;
        else a.z1 = at - LANE_W / 2, c.z0 = at + LANE_W / 2, lane.z0 = a.z1, lane.z1 = c.z0;
        blk.r = a;
        p.blocks.push_back({c, BlockKind::Perimeter});
        p.streets.push_back({lane, StreetKind::Lane, !alongZ, 0.0f, false});
    }

    // ---------------------------------------------------------------- buildings
    auto streetMask = [&](const Rect& lot, const Rect& blk) {
        uint8_t m = 0;
        constexpr float E = 0.05f;
        if (std::abs(lot.z0 - blk.z0) < E) m |= 1;
        if (std::abs(lot.x1 - blk.x1) < E) m |= 2;
        if (std::abs(lot.z1 - blk.z1) < E) m |= 4;
        if (std::abs(lot.x0 - blk.x0) < E) m |= 8;
        return m;
    };
    const float maxDist = length(Vec2{p.inner.width(), p.inner.depth()}) * 0.5f;
    auto addTenement = [&](const Rect& lot, int block, const Rect& blk) {
        if (lot.overlaps(p.dungeonSite.area, -0.01f)) return;
        if (lot.width() < 4.5f || lot.depth() < 4.5f) return;
        CityBuilding b;
        b.r = lot;
        b.block = block;
        b.seed = hash2(seed ^ 0xb1du, int(lot.x0 * 8), int(lot.z0 * 8));
        b.street = streetMask(lot, blk);
        const Vec2 c = lot.center();
        const float central = 1.0f - std::clamp(length(c - pc) / maxDist, 0.0f, 1.0f);
        const bool onAvenue = std::abs(c.x - lx[size_t(avX)].pos) < 40 || std::abs(c.y - lz[size_t(avZ)].pos) < 40;
        const float base = 3.2f + central * 5.2f + (onAvenue ? 0.8f : 0.0f) + style.storeyBonus;
        b.storeys = std::clamp(int(std::lround(base + float(int(b.seed % 5u) - 2) * 0.6f)), 3, 9);
        const float rr = rnd01(hashU32(b.seed));
        if (b.storeys >= 6) b.roof = rr < 0.45f ? RoofKind::Flat : rr < 0.9f ? RoofKind::Mansard : RoofKind::Gable;
        else b.roof = rr < 0.3f ? RoofKind::Flat : rr < 0.6f ? RoofKind::Mansard : RoofKind::Gable;
        // ridges run along the street front
        b.ridgeAlongX = (b.street & 5) ? true : (b.street & 10) ? false : lot.width() >= lot.depth();
        b.style = int((b.seed >> 8) % 4u);
        b.chimneys = 1 + int((b.seed >> 12) % 2u);
        b.height = CityPlan::GROUND_STOREY + float(b.storeys - 1) * CityPlan::STOREY;
        p.buildings.push_back(b);
    };
    for (size_t bi = 0; bi < p.blocks.size(); ++bi) {
        const CityBlock& blk = p.blocks[bi];
        const Rect& r = blk.r;
        Rng lr(hash2(seed, int(bi), 7));
        if (blk.kind == BlockKind::Plaza) continue;
        if (blk.kind == BlockKind::Factory) {
            const float yard = 5.0f;
            Rect hall{r.x0 + yard, r.z0 + yard, r.x1 - yard, r.z1 - yard};
            std::vector<Rect> halls{hall};
            if (hall.width() > 48) {
                const float at = hall.x0 + hall.width() * float(lr.range(0.4, 0.6));
                halls = {{hall.x0, hall.z0, at - 3, hall.z1}, {at + 3, hall.z0, hall.x1, hall.z1}};
            }
            for (const Rect& h : halls) {
                CityBuilding b;
                b.r = h;
                b.kind = BuildingKind::Factory;
                b.roof = RoofKind::Sawtooth;
                b.block = int(bi);
                b.seed = hash2(seed ^ 0xfac7u, int(h.x0), int(h.z0));
                b.storeys = 1;
                b.height = float(lr.range(9.5, 13.0));
                b.street = 15;  // every wall faces the yard
                b.ridgeAlongX = h.width() < h.depth();
                p.buildings.push_back(b);
            }
            // tall chimneys in the yard
            const int n = 1 + int(lr.next() * 2.0);
            for (int k = 0; k < n; ++k) {
                const float cx = k == 0 ? r.x0 + 2.6f : r.x1 - 2.6f, cz = k == 0 ? r.z0 + 2.6f : r.z1 - 2.6f;
                p.props.push_back({CityPropKind::Chimney, {cx, p.groundAt(cx, cz), cz}, 0, float(lr.range(28, 40)), lr.nextU32(), 1.7f});
            }
            for (int k = 0; k < 6; ++k) {
                const float t = float(lr.range(0.15, 0.85));
                const bool sx = k % 2 == 0;
                const float px = sx ? r.x0 + r.width() * t : (k < 3 ? r.x0 + 2.2f : r.x1 - 2.2f);
                const float pz = sx ? (k < 3 ? r.z0 + 2.2f : r.z1 - 2.2f) : r.z0 + r.depth() * t;
                p.props.push_back({CityPropKind::Crates, {px, p.groundAt(px, pz), pz}, float(lr.range(0, 6.28)), 1, lr.nextU32(), 0.9f});
            }
            continue;
        }
        const float D = float(lr.range(12.0, 15.0));
        if (std::min(r.width(), r.depth()) < 2 * D + 8) {  // narrow block: through lots
            const bool alongX = r.width() >= r.depth();
            float t = alongX ? r.x0 : r.z0;
            for (float l : splitLength(alongX ? r.width() : r.depth(), 9, 17, lr)) {
                addTenement(alongX ? Rect{t, r.z0, t + l, r.z1} : Rect{r.x0, t, r.x1, t + l}, int(bi), r);
                t += l;
            }
            continue;
        }
        float t = r.x0;
        for (float l : splitLength(r.width(), 9, 17, lr)) {  // rows along -z and +z (incl. corners)
            addTenement({t, r.z0, t + l, r.z0 + D}, int(bi), r);
            t += l;
        }
        t = r.x0;
        for (float l : splitLength(r.width(), 9, 17, lr)) {
            addTenement({t, r.z1 - D, t + l, r.z1}, int(bi), r);
            t += l;
        }
        t = r.z0 + D;
        for (float l : splitLength(r.depth() - 2 * D, 9, 17, lr)) {  // columns between them
            addTenement({r.x0, t, r.x0 + D, t + l}, int(bi), r);
            addTenement({r.x1 - D, t, r.x1, t + l}, int(bi), r);
            t += l;
        }
    }
    // landmark domes: the corner lots facing the plaza and a few avenue corners
    for (CityBuilding& b : p.buildings) {
        if (b.kind != BuildingKind::Tenement) continue;
        const int sidesOnStreet = std::popcount(unsigned(b.street));
        if (sidesOnStreet < 2) continue;
        const Vec2 c = b.r.center();
        const float dPlaza = std::max(std::abs(c.x - pc.x) - p.plaza.width() / 2, std::abs(c.y - pc.y) - p.plaza.depth() / 2);
        const bool facesPlaza = dPlaza < 30 && dPlaza > 0 && std::abs(c.x - pc.x) > p.plaza.width() / 2 - 2 && std::abs(c.y - pc.y) > p.plaza.depth() / 2 - 2;
        if (facesPlaza || rnd01(hash2(b.seed, 3, 9)) < style.domeChance) {
            b.roof = RoofKind::Dome;
            b.storeys = std::min(8, b.storeys + (facesPlaza ? 2 : 1));
            b.height = CityPlan::GROUND_STOREY + float(b.storeys - 1) * CityPlan::STOREY;
        }
    }

    // ---------------------------------------------------------------- CONCEPT: gothic skyline
    // corner turrets where two streets meet, spires over tall gabled / mansard houses, one clock tower on the plaza
    {
        int towerAt = -1;
        float towerScore = 0;
        for (size_t i = 0; i < p.buildings.size(); ++i) {
            CityBuilding& b = p.buildings[i];
            if (b.kind != BuildingKind::Tenement || b.roof == RoofKind::Dome) continue;
            for (int c = 0; c < 4; ++c) {  // corner c joins street sides c and c + 1
                const bool corner = ((b.street >> c) & 1) && ((b.street >> ((c + 1) % 4)) & 1);
                if (corner && b.storeys >= 4 && rnd01(hash2(b.seed, c, 41)) < 0.55f) b.turrets |= uint8_t(1u << c);
            }
            if (b.storeys >= 5 && b.roof != RoofKind::Flat && rnd01(hash2(b.seed, 5, 43)) < 0.35f) b.spire = true;
            if (b.storeys >= 7 && rnd01(hash2(b.seed, 6, 47)) < 0.22f) {  // belfries: short towers with a spire
                b.tower = 2 * CityPlan::STOREY;
                b.spire = false;
            }
            const Vec2 c = b.r.center();
            const float dPlaza = std::max(std::abs(c.x - pc.x) - p.plaza.width() / 2, std::abs(c.y - pc.y) - p.plaza.depth() / 2);
            const float score = (dPlaza > 0 && dPlaza < 25 ? 1.0f : 0.0f) * std::min(b.r.width(), b.r.depth());
            if (score > towerScore) towerScore = score, towerAt = int(i);
        }
        if (towerAt >= 0) {
            CityBuilding& b = p.buildings[size_t(towerAt)];
            b.tower = 4 * CityPlan::STOREY;
            b.clock = true;
            b.spire = false;
            b.turrets = 0;
        }
    }

    for (CityBuilding& b : p.buildings) {
        const Vec2 bc = b.r.center();
        const float xs[3] = {b.r.x0, bc.x, b.r.x1};
        const float zs[3] = {b.r.z0, bc.y, b.r.z1};
        float hi = p.groundAt(bc.x, bc.y);
        for (float bx : xs)
            for (float bz : zs) hi = std::max(hi, p.groundAt(bx, bz));
        b.baseY = hi + 0.04f;
    }

    // ---------------------------------------------------------------- walls and gates
    const float aX = lx[size_t(avX)].pos, aZ = lz[size_t(avZ)].pos;
    const float gw = 14.0f;
    p.gates = {{{aX, p.bounds.z0 + CityPlan::WALL / 2}, 0, gw}, {{aX, p.bounds.z1 - CityPlan::WALL / 2}, 0, gw},
               {{p.bounds.x0 + CityPlan::WALL / 2, aZ}, PI / 2, gw}, {{p.bounds.x1 - CityPlan::WALL / 2, aZ}, PI / 2, gw}};
    if (style.coastal) {
        p.walls = {{p.bounds.x0, p.bounds.z0, aX - gw / 2, p.inner.z0}, {aX + gw / 2, p.bounds.z0, p.bounds.x1, p.inner.z0},
                   {p.bounds.x0, p.inner.z1, p.bounds.x0 + 48.0f, p.bounds.z1}, {p.bounds.x1 - 48.0f, p.inner.z1, p.bounds.x1, p.bounds.z1},
                   {p.bounds.x0, p.inner.z0, p.inner.x0, aZ - gw / 2}, {p.bounds.x0, aZ + gw / 2, p.inner.x0, p.inner.z1},
                   {p.inner.x1, p.inner.z0, p.bounds.x1, aZ - gw / 2}, {p.inner.x1, aZ + gw / 2, p.bounds.x1, p.inner.z1}};
    } else {
        p.walls = {{p.bounds.x0, p.bounds.z0, aX - gw / 2, p.inner.z0}, {aX + gw / 2, p.bounds.z0, p.bounds.x1, p.inner.z0},
                   {p.bounds.x0, p.inner.z1, aX - gw / 2, p.bounds.z1}, {aX + gw / 2, p.inner.z1, p.bounds.x1, p.bounds.z1},
                   {p.bounds.x0, p.inner.z0, p.inner.x0, aZ - gw / 2}, {p.bounds.x0, aZ + gw / 2, p.inner.x0, p.inner.z1},
                   {p.inner.x1, p.inner.z0, p.bounds.x1, aZ - gw / 2}, {p.inner.x1, aZ + gw / 2, p.bounds.x1, p.inner.z1}};
    }
    if (!style.openGates)
        for (const CityGate& g : p.gates)
            p.walls.push_back(g.yaw == 0 ? Rect{g.pos.x - gw / 2, g.pos.y - CityPlan::WALL / 2, g.pos.x + gw / 2, g.pos.y + CityPlan::WALL / 2}
                                         : Rect{g.pos.x - CityPlan::WALL / 2, g.pos.y - gw / 2, g.pos.x + CityPlan::WALL / 2, g.pos.y + gw / 2});
    for (const CityGate& g : p.gates) {  // sentry boxes inside the gate
        const Vec2 along = g.yaw == 0 ? Vec2{1, 0} : Vec2{0, 1};
        const Vec2 inward = g.yaw == 0 ? Vec2{0, g.pos.y < best.y ? 1.0f : -1.0f} : Vec2{g.pos.x < best.x ? 1.0f : -1.0f, 0};
        for (float s : {-1.0f, 1.0f}) {
            const Vec2 q = g.pos + along * (s * (g.width / 2 + 1.6f)) + inward * 3.4f;
            p.props.push_back({CityPropKind::GuardPost, {q.x, p.groundAt(q.x, q.y), q.y}, std::atan2(inward.x, inward.y), 1, hash2(seed, int(q.x), int(q.y)), 0.9f});
        }
    }

    p.buildGrid();
    for (int i = 0; i < int(p.buildings.size()); ++i) {
        p.interiors.push_back(planInterior(p, i));
        const BuildingInterior& in = p.interiors.back();
        const float by = p.buildings[size_t(i)].baseY;
        const Vec3 lampCol = style.theme == 4 ? Vec3{0.55f, 1.35f, 2.25f} : Vec3{1.0f, 0.62f, 0.3f} * 2.2f;
        for (const Furniture& f : in.furniture)
            if (f.kind == FurnitureKind::Lamp)
                p.lights.push_back({{f.pos.x, by + f.pos.y - 0.75f, f.pos.z}, roomLampRadius(in, f), lampCol, 0.06f, CityLight::Window});
        for (const Furniture& f : in.upperFurniture)
            if (f.kind == FurnitureKind::Lamp)
                p.lights.push_back({{f.pos.x, by + f.pos.y - 0.75f, f.pos.z}, 5.5f, lampCol, 0.06f, CityLight::Window});
    }

    {
        const Rect& z = p.plaza;
        auto at = [&](float u, float v) { return Vec2{z.x0 + z.width() * u, z.z0 + z.depth() * v}; };
        const Vec2 c = z.center();
        if (style.theme == 0) {
            p.props.push_back({CityPropKind::HeroStatue, {c.x, p.groundAt(c.x, c.y), c.y}, PI * 0.25f, 1.0f, seed, 3.2f});
            for (float u : {0.14f, 0.86f})
                for (float v : {0.14f, 0.86f}) {
                    const Vec2 q = at(u, v);
                    p.props.push_back({CityPropKind::Banner, {q.x, p.groundAt(q.x, q.y), q.y}, u < 0.5f ? 0.0f : PI, 1.0f, hash2(seed, int(u * 13), int(v * 13)), 0.3f});
                }
        } else if (style.theme == 4) {
            p.props.push_back({CityPropKind::AetherOrrery, {c.x, p.groundAt(c.x, c.y), c.y}, 0.0f, 1.0f, seed, 3.8f});
        } else if (style.theme == 2) {
            p.props.push_back({CityPropKind::HarborCrane, {c.x, p.groundAt(c.x, c.y), c.y}, 0.4f, 0.85f, seed, 2.4f});
        } else if (style.theme == 3) {
            p.props.push_back({CityPropKind::Crates, {c.x, p.groundAt(c.x, c.y), c.y}, 0.3f, 1.8f, seed, 1.4f});
        } else {
            p.props.push_back({CityPropKind::Monument, {c.x, p.groundAt(c.x, c.y), c.y}, 0, 1, seed, 3.4f});
        }
        for (float u : {0.3f, 0.42f, 0.58f, 0.7f})
            for (float v : {0.66f, 0.75f}) {
                const Vec2 q = at(u, v);
                p.props.push_back({CityPropKind::MarketStall, {q.x, p.groundAt(q.x, q.y), q.y}, v < 0.7f ? PI : 0.0f, 1, hash2(seed, int(u * 100), int(v * 100)), 1.4f});
            }
        for (float u : {0.25f, 0.75f}) {
            for (float v : {0.04f, 0.96f}) {
                const Vec2 q = at(u, v);
                p.props.push_back({CityPropKind::Bench, {q.x, p.groundAt(q.x, q.y), q.y}, v < 0.5f ? 0.0f : PI, 1, hash2(seed, int(u * 10), int(v * 10)), 0.6f});
            }
            const Vec2 q0 = at(0.04f, u), q1 = at(0.96f, u);
            p.props.push_back({CityPropKind::Bench, {q0.x, p.groundAt(q0.x, q0.y), q0.y}, PI / 2, 1, hash2(seed, 5, int(u * 10)), 0.6f});
            p.props.push_back({CityPropKind::Bench, {q1.x, p.groundAt(q1.x, q1.y), q1.y}, -PI / 2, 1, hash2(seed, 6, int(u * 10)), 0.6f});
        }
        for (float u : {0.33f, 0.67f})
            for (float v : {0.33f, 0.67f}) {
                const Vec2 q = at(u, v);
                p.props.push_back({CityPropKind::GasLamp, {q.x, p.groundAt(q.x, q.y), q.y}, 0, 1.0f, hash2(seed, int(u * 7), int(v * 7)), 0.2f});
            }
        p.spawn = at(0.5f, 0.2f);
        p.spawnYaw = 0;
    }

    // ---------------------------------------------------------------- street furniture
    auto inRoadway = [&](float x, float z, float pad) {
        for (const CityStreet& s : p.streets) {
            const float sw = s.sidewalk;
            const Rect road = s.alongX ? Rect{s.r.x0, s.r.z0 + sw, s.r.x1, s.r.z1 - sw} : Rect{s.r.x0 + sw, s.r.z0, s.r.x1 - sw, s.r.z1};
            if (road.contains(x, z, -pad)) return true;
        }
        return false;
    };
    for (size_t si = 0; si < p.streets.size(); ++si) {
        const CityStreet& s = p.streets[si];
        Rng sr(hash2(seed, int(si), 101));
        const float len = s.alongX ? s.r.width() : s.r.depth();
        const float a0 = s.alongX ? s.r.x0 : s.r.z0;
        const float c = s.alongX ? s.r.center().y : s.r.center().x;
        const float hw = (s.alongX ? s.r.depth() : s.r.width()) / 2;
        auto world = [&](float along, float across) { return s.alongX ? Vec2{a0 + along, c + across} : Vec2{c + across, a0 + along}; };
        auto ok = [&](Vec2 q, float pad) {
            return !p.blocked(q.x, q.y, pad) && !p.plaza.contains(q.x, q.y, -pad) && !p.dungeonSite.area.contains(q.x, q.y, -pad);
        };
        // gas lamps on both sidewalks, staggered
        if (s.sidewalk > 0) {
            for (int side : {-1, 1}) {
                const float across = float(side) * (hw - s.sidewalk + 0.45f);
                for (float t = (side < 0 ? 6.0f : 16.0f); t < len - 4; t += 20.0f) {
                    const Vec2 q = world(t, across);
                    if (!ok(q, 1.0f) || inRoadway(q.x, q.y, 1.5f)) continue;
                    const float yaw = s.alongX ? (side < 0 ? 0.0f : PI) : (side < 0 ? PI / 2 : -PI / 2);
                    p.props.push_back({CityPropKind::GasLamp, {q.x, p.groundAt(q.x, q.y) + CityPlan::SIDEWALK_Y, q.y}, yaw, 1.0f, sr.nextU32(), 0.2f});
                }
            }
        }
        const float road = hw - s.sidewalk;
        for (float t = float(sr.range(8, 30)); t < len - 6; t += float(sr.range(22, 45))) {
            const float across = float(sr.range(-1, 1)) * std::max(0.0f, road - 1.2f) * (s.tram ? 0.25f : 1.0f);
            const Vec2 q = world(t, s.tram ? (across > 0 ? road - 1.0f : -road + 1.0f) : across);
            if (!ok(q, 0.8f)) continue;
            p.props.push_back({CityPropKind::SteamVent, {q.x, p.groundAt(q.x, q.y), q.y}, float(sr.range(0, 6.28)), 1, sr.nextU32(), 0});
        }
        if (s.kind == StreetKind::Street || s.kind == StreetKind::Lane) {
            for (float t = float(sr.range(10, 40)); t < len - 10; t += float(sr.range(45, 90))) {
                const Vec2 q = world(t, 0);
                const Vec2 e0 = world(t, -hw - 1.0f), e1 = world(t, hw + 1.0f);
                if (p.buildingAt(e0.x, e0.y) < 0 || p.buildingAt(e1.x, e1.y) < 0 || inRoadway(q.x, q.y, -0.1f) == false) continue;
                bool cross = false;
                for (const CityStreet& o : p.streets)
                    if (&o != &s && o.alongX != s.alongX && o.r.contains(q.x, q.y, -2.0f)) cross = true;
                if (cross) continue;
                p.props.push_back({CityPropKind::PipeBridge, {q.x, p.groundAt(q.x, q.y) + float(sr.range(7.0, 9.5)), q.y}, s.alongX ? PI / 2 : 0.0f, hw * 2, sr.nextU32(), 0});
            }
        }
        if (s.kind == StreetKind::Avenue && (style.theme == 0 || style.theme == 4)) {
            for (float t = 18.0f; t < len - 18.0f; t += 28.0f) {
                for (int side : {-1, 1}) {
                    const Vec2 q = world(t, float(side) * (hw - s.sidewalk + 0.65f));
                    if (!ok(q, 1.2f) || inRoadway(q.x, q.y, 1.2f)) continue;
                    const float yaw = s.alongX ? (side < 0 ? 0.0f : PI) : (side < 0 ? PI / 2 : -PI / 2);
                    p.props.push_back({CityPropKind::Banner, {q.x, p.groundAt(q.x, q.y) + CityPlan::SIDEWALK_Y, q.y}, yaw, 1.0f, sr.nextU32(), 0.25f});
                }
            }
        } else if (style.theme == 3 && s.kind == StreetKind::Street) {
            for (float t = 22.0f; t < len - 20.0f; t += 34.0f) {
                const int side = (int(t) % 2 == 0) ? -1 : 1;
                const Vec2 q = world(t, float(side) * (hw - s.sidewalk + 0.5f));
                if (!ok(q, 1.0f)) continue;
                const float yaw = s.alongX ? (side < 0 ? 0.0f : PI) : (side < 0 ? PI / 2 : -PI / 2);
                p.props.push_back({CityPropKind::Banner, {q.x, p.groundAt(q.x, q.y) + CityPlan::SIDEWALK_Y, q.y}, yaw, 0.9f, sr.nextU32(), 0.25f});
            }
        }
        if (s.tram) {
            const float along = (s.alongX ? pc.x : pc.y) - a0;
            for (int side : {-1, 1}) {
                const Vec2 q = world(along + float(side) * 8.0f, float(side) * (hw - 0.9f - 1.5f));
                if (!ok(q, 1.0f)) continue;
                const float yaw = s.alongX ? (side < 0 ? 0.0f : PI) : (side < 0 ? PI / 2 : -PI / 2);
                p.props.push_back({CityPropKind::TramStop, {q.x, p.groundAt(q.x, q.y) + CityPlan::SIDEWALK_Y, q.y}, yaw, 1, sr.nextU32(), 0.8f});
            }
        }
    }
    for (const CityBuilding& b : p.buildings)
        if (b.kind == BuildingKind::Tenement && b.roof == RoofKind::Flat && b.r.width() > 8 && b.r.depth() > 8 && (b.seed >> 20) % 3 == 0) {
            const Vec2 c = b.r.center();
            p.props.push_back({CityPropKind::WaterTank, {c.x, b.baseY + b.height, c.y}, float((b.seed >> 4) % 4) * PI / 2, 1, b.seed, 0});
        }

    if (style.fringe) {
        Rng fr(seed ^ 0xf41u);
        auto outside = [&](float minD, float maxD) {
            for (int tries = 0; tries < 40; ++tries) {
                const int side = int(fr.next() * 4);
                const float t = float(fr.range(-0.6, 0.6));
                const float d = float(fr.range(minD, maxD));
                Vec2 q = best;
                const float hs = half + d;
                if (side == 0) q = {best.x + t * (half * 2 + d), best.y - hs};
                else if (side == 1) q = {best.x + hs, best.y + t * (half * 2 + d)};
                else if (side == 2) q = {best.x + t * (half * 2 + d), best.y + hs};
                else q = {best.x - hs, best.y + t * (half * 2 + d)};
                if (std::abs(q.x - aX) < 16 || std::abs(q.y - aZ) < 16) continue;  // keep the gate roads free
                if (hf.height(q.x, q.y) < 2.0f) continue;
                return q;
            }
            return Vec2{1e9f, 1e9f};
        };
        for (int k = 0; k < 10; ++k) {
            const Vec2 q = outside(25, 100);
            if (q.x > 1e8f) continue;
            const float s = float(fr.range(5, 12));
            p.props.push_back({CityPropKind::SlagHeap, {q.x, hf.height(q.x, q.y) - 0.6f, q.y}, float(fr.range(0, 6.28)), s, fr.nextU32(), s * 0.7f});
        }
        for (int k = 0; k < 46; ++k) {
            const Vec2 q = outside(8, 110);
            if (q.x > 1e8f) continue;
            p.props.push_back({CityPropKind::DeadTree, {q.x, hf.height(q.x, q.y) - 0.1f, q.y}, float(fr.range(0, 6.28)), float(fr.range(0.75, 1.3)), fr.nextU32(), 0.3f});
        }
    }
    p.buildGrid();
    p.buildReach();

    // ---------------------------------------------------------------- lights and steam
    const Vec3 gas{1.0f * 3.2f, 0.62f * 3.2f, 0.3f * 3.2f};
    if (style.coastal) {
        const float zEdge = p.inner.z1;
        for (int k = 0; k < 4; ++k) {
            const float px = p.inner.x0 + 68.0f + float(k) * 96.0f;
            const float py = p.groundAt(px, zEdge);
            p.props.push_back({CityPropKind::PierDeck, {px, py, zEdge}, 0.0f, 1.0f, hash2(seed, k, 501), 0.0f});
            p.props.push_back({CityPropKind::HarborCrane, {px + 18.0f, p.groundAt(px + 18.0f, zEdge - 3.5f), zEdge - 3.5f}, PI * 0.5f, 1.0f, hash2(seed, k, 502), 2.2f});
            const float shipYaw = (k % 2 == 0 ? 0.0f : PI) + (k == 1 ? 0.22f : -0.14f);
            const float shipZ = (k % 2 == 0) ? zEdge + 28.0f : zEdge + 54.0f;
            p.props.push_back({CityPropKind::HarborShip, {px + (k % 2 == 0 ? 14.0f : -18.0f), 0.0f, shipZ}, shipYaw, 1.0f, hash2(seed, k, 503), 0.0f});
        }
    }
    for (const CityProp& pr : p.props) {
        switch (pr.kind) {
            case CityPropKind::GasLamp: {
                const Vec3 arm{std::sin(pr.yaw) * 0.55f, 0, std::cos(pr.yaw) * 0.55f};
                p.lights.push_back({pr.pos + arm + Vec3{0, 3.75f, 0}, 11.0f, gas, 0.12f, CityLight::GasLamp});
                break;
            }
            case CityPropKind::SteamVent: p.steam.push_back({pr.pos + Vec3{0, 0.05f, 0}, {0, 1, 0}, 0.6f + 0.6f * rnd01(pr.seed)}); break;
            case CityPropKind::Chimney: {
                p.steam.push_back({pr.pos + Vec3{0, pr.scale + 0.5f, 0}, {0, 1, 0}, 3.0f});
                break;
            }
            case CityPropKind::PipeBridge: {
                const Vec3 d = pr.yaw == 0 ? Vec3{0, -0.3f, 1} : Vec3{1, -0.3f, 0};
                if (pr.seed % 3 == 0) p.steam.push_back({pr.pos + Vec3{0, 0.3f, 0}, normalize(d), 0.35f});
                break;
            }
            case CityPropKind::Monument: p.lights.push_back({pr.pos + Vec3{0, 5.4f, 0}, 14.0f, Vec3{4.0f, 1.8f, 0.6f}, 0.45f, CityLight::Furnace}); break;
            case CityPropKind::AetherOrrery:
                p.lights.push_back({pr.pos + Vec3{0, 6.6f, 0}, 14.0f, Vec3{0.42f, 1.15f, 1.95f}, 0.18f, CityLight::GasLamp});
                break;
            case CityPropKind::PierDeck:
                p.lights.push_back({pr.pos + Vec3{0, 3.25f, 17.0f}, 12.0f, gas, 0.15f, CityLight::GasLamp});
                break;
            case CityPropKind::GuardPost: p.lights.push_back({pr.pos + Vec3{0, 2.6f, 0}, 7.0f, gas * 0.6f, 0.15f, CityLight::GasLamp}); break;
            default: break;
        }
    }
    for (size_t i = 0; i < p.buildings.size(); ++i) {
        const CityBuilding& b = p.buildings[i];
        for (const Vec3& t : buildingChimneys(p, b))
            if ((b.seed >> 3) % 2 == 0) p.steam.push_back({t, {0, 1, 0}, 0.35f});
        for (const FacadeSide& f : facadeSides(p, int(i))) {
            if (!f.street) continue;
            for (int bay = 0; bay < f.bays; ++bay) {
                const Vec2 m = f.origin + f.along * ((float(bay) + 0.5f) * f.bayWidth) + f.normal * 0.8f;
                if (b.kind == BuildingKind::Factory) {
                    if (bayKind(b, f, 0, bay) == Bay::FactoryGate)
                        p.lights.push_back({{m.x, b.baseY + 2.5f, m.y}, 12.0f, Vec3{4.0f, 1.5f, 0.35f}, 0.5f, CityLight::Furnace});
                    continue;
                }
                for (int s = 0; s < std::min(2, b.storeys); ++s) {
                    const Bay k = bayKind(b, f, s, bay);
                    if (k == Bay::Blank || k == Bay::Arch || !windowLit(b, f.side, s, bay)) continue;
                    const bool shop = k == Bay::Shop;
                    p.lights.push_back({{m.x, b.baseY + storeyBase(s) + (s == 0 ? 2.2f : 1.9f), m.y}, shop ? 7.0f : 5.0f,
                                        shop ? Vec3{2.0f, 1.25f, 0.6f} : Vec3{1.1f, 0.7f, 0.35f}, 0.05f, shop ? CityLight::Shop : CityLight::Window});
                }
            }
        }
    }
    for (const CityStreet& st : p.streets) {
        if (st.kind != StreetKind::Street && st.kind != StreetKind::Lane) continue;
        const float len = st.alongX ? st.r.width() : st.r.depth();
        const float across = st.alongX ? st.r.depth() : st.r.width();
        if (across > 16 || len < 24) continue;
        const uint32_t h = hash2(seed ^ 0xb21du, int(st.r.x0), int(st.r.z0));
        if (rnd01(h) > style.bridgeDensity) continue;
        const float t = 0.3f + 0.4f * rnd01(hashU32(h));
        const float along = (st.alongX ? st.r.x0 : st.r.z0) + len * t;
        auto at = [&](float off) { return st.alongX ? Vec2{along, off} : Vec2{off, along}; };
        const float lo = st.alongX ? st.r.z0 : st.r.x0, hi = st.alongX ? st.r.z1 : st.r.x1;
        const int ba = p.buildingAt(at(lo - 1.5f).x, at(lo - 1.5f).y), bb = p.buildingAt(at(hi + 1.5f).x, at(hi + 1.5f).y);
        if (ba < 0 || bb < 0) continue;
        const CityBuilding &A = p.buildings[size_t(ba)], &B = p.buildings[size_t(bb)];
        if (A.kind != BuildingKind::Tenement || B.kind != BuildingKind::Tenement || std::min(A.storeys, B.storeys) < 5) continue;
        const float by = std::max(A.baseY, B.baseY);
        const float y = by + storeyBase(3) + 0.05f;
        const float fa = st.alongX ? A.r.z1 : A.r.x1, fb = st.alongX ? B.r.z0 : B.r.x0;
        const Vec2 pa = st.alongX ? Vec2{along, fa} : Vec2{fa, along}, pb = st.alongX ? Vec2{along, fb} : Vec2{fb, along};
        p.bridges.push_back({{pa.x, y, pa.y}, {pb.x, y, pb.y}});
        if (style.bridgeDensity > 0.6f && std::min(A.storeys, B.storeys) >= 7) {
            const float y2 = by + storeyBase(5) + 0.05f;
            p.bridges.push_back({{pa.x, y2, pa.y}, {pb.x, y2, pb.y}});
        }
    }
    {
        Rng ar(hash2(seed, 0xa1, 0x5));
        for (int k = 0; k < style.airships; ++k) {
            const float x = p.inner.x0 + p.inner.width() * float(ar.range(0.15, 0.85));
            const float z = p.inner.z0 + p.inner.depth() * float(ar.range(0.15, 0.85));
            p.airships.push_back({{x, p.groundAt(x, z) + float(ar.range(85.0, 140.0)), z}, float(ar.range(0.0, 6.28)), ar.nextU32()});
        }
    }
    return p;
}

// ===================================================================== navigation

CityNav cityNav(const CityPlan& plan) {
    using N = CityNav;
    N nav;
    auto node = [&](Vec2 p, N::NodeKind k) {
        nav.nodes.push_back({p, k});
        return int(nav.nodes.size() - 1);
    };
    auto edge = [&](int a, int b, float w, N::EdgeKind k) { nav.edges.push_back({a, b, w, k}); };
    auto clear = [&](Vec2 a, Vec2 b) {  // straight segment free of buildings and the wall
        const float len = length(b - a);
        const int n = std::max(1, int(len / 0.5f));
        for (int i = 0; i <= n; ++i) {
            const Vec2 q = a + (b - a) * (float(i) / float(n));
            if (plan.blocked(q.x, q.y, 0.05f)) return false;
        }
        return true;
    };

    // ---- street intersections and the roadway between them
    const size_t nx = plan.linesX.size(), nz = plan.linesZ.size();
    std::vector<int> inter(nx * nz);
    for (size_t j = 0; j < nz; ++j)
        for (size_t i = 0; i < nx; ++i) inter[j * nx + i] = node({plan.linesX[i], plan.linesZ[j]}, N::NodeKind::Street);
    for (size_t j = 0; j < nz; ++j)
        for (size_t i = 0; i + 1 < nx; ++i) edge(inter[j * nx + i], inter[j * nx + i + 1], 5.0f, N::EdgeKind::Street);
    for (size_t i = 0; i < nx; ++i)
        for (size_t j = 0; j + 1 < nz; ++j) edge(inter[j * nx + i], inter[(j + 1) * nx + i], 5.0f, N::EdgeKind::Street);
    // gates: a node in each opening, joined to the nearest intersection
    for (const CityGate& g : plan.gates) {
        const int n = node(g.pos, N::NodeKind::Street);
        int bestI = 0;
        float bd = 1e9f;
        for (int k : inter)
            if (length(nav.nodes[size_t(k)].pos - g.pos) < bd) bd = length(nav.nodes[size_t(k)].pos - g.pos), bestI = k;
        edge(n, bestI, 6.0f, N::EdgeKind::Street);
    }

    // ---- sidewalk rings around every block (walking line NAV_INSET outside the block edge)
    std::vector<int> corners;
    for (const CityBlock& b : plan.blocks) {
        const Rect& r = b.r;
        const float o = NAV_INSET;
        const Vec2 c[4] = {{r.x0 - o, r.z0 - o}, {r.x1 + o, r.z0 - o}, {r.x1 + o, r.z1 + o}, {r.x0 - o, r.z1 + o}};
        int id[4];
        for (int k = 0; k < 4; ++k) corners.push_back(id[k] = node(c[k], N::NodeKind::Sidewalk));
        for (int k = 0; k < 4; ++k) edge(id[k], id[(k + 1) % 4], 2.0f, N::EdgeKind::Sidewalk);
        if (b.kind == BlockKind::Plaza) {  // walkable square: a ring of nodes around the monument
            auto at = [&](float u, float v) { return Vec2{r.x0 + r.width() * u, r.z0 + r.depth() * v}; };
            const float uv[8][2] = {{0.15f, 0.15f}, {0.5f, 0.15f}, {0.85f, 0.15f}, {0.85f, 0.5f}, {0.85f, 0.85f}, {0.5f, 0.85f}, {0.15f, 0.85f}, {0.15f, 0.5f}};
            int ring[8];
            for (int k = 0; k < 8; ++k) ring[k] = node(at(uv[k][0], uv[k][1]), N::NodeKind::Plaza);
            for (int k = 0; k < 8; ++k) edge(ring[k], ring[(k + 1) % 8], 4.0f, N::EdgeKind::Sidewalk);
            const int cornerRing[4] = {ring[0], ring[2], ring[4], ring[6]};
            for (int k = 0; k < 4; ++k) edge(id[k], cornerRing[k], 4.0f, N::EdgeKind::Sidewalk);
        }
    }
    // crossings: corners of neighbouring blocks across a street, and corners to the intersection
    for (size_t a = 0; a < corners.size(); ++a)
        for (size_t b = a + 1; b < corners.size(); ++b) {
            const Vec2 pa = nav.nodes[size_t(corners[a])].pos, pb = nav.nodes[size_t(corners[b])].pos;
            const Vec2 d = pb - pa;
            if ((std::abs(d.x) < 0.5f || std::abs(d.y) < 0.5f) && length(d) < 16.0f && length(d) > 0.1f && (a / 4 != b / 4) && clear(pa, pb))
                edge(corners[a], corners[b], 3.0f, N::EdgeKind::Crossing);
        }
    for (int k : inter)
        for (int c : corners) {
            const Vec2 d = nav.nodes[size_t(c)].pos - nav.nodes[size_t(k)].pos;
            if (length(d) < 13.0f && clear(nav.nodes[size_t(k)].pos, nav.nodes[size_t(c)].pos)) edge(k, c, 3.0f, N::EdgeKind::Crossing);
        }
    // lanes: their ends join the corner nodes beside them
    for (const CityStreet& s : plan.streets) {
        if (s.kind != StreetKind::Lane) continue;
        const Vec2 c = s.r.center();
        const Vec2 e0 = s.alongX ? Vec2{s.r.x0, c.y} : Vec2{c.x, s.r.z0}, e1 = s.alongX ? Vec2{s.r.x1, c.y} : Vec2{c.x, s.r.z1};
        const int n0 = node(e0, N::NodeKind::Street), n1 = node(e1, N::NodeKind::Street);
        edge(n0, n1, 4.0f, N::EdgeKind::Street);
        for (int n : {n0, n1})
            for (int cn : corners)
                if (length(nav.nodes[size_t(cn)].pos - nav.nodes[size_t(n)].pos) < 4.0f) edge(n, cn, 2.0f, N::EdgeKind::Crossing);
    }

    // ---- POIs
    auto addPoi = [&](Vec2 pos, float facing, N::PoiKind k, int building) { nav.pois.push_back({pos, facing, k, building, -1}); };
    for (size_t i = 0; i < plan.buildings.size(); ++i) {
        const CityBuilding& b = plan.buildings[i];
        for (const FacadeSide& f : facadeSides(plan, int(i))) {
            if (!f.street) continue;
            const float yaw = std::atan2(f.normal.x, f.normal.y);
            for (int bay = 0; bay < f.bays; ++bay) {
                const Bay k = bayKind(b, f, 0, bay);
                const Vec2 m = f.origin + f.along * ((float(bay) + 0.5f) * f.bayWidth) + f.normal * 0.6f;
                const uint32_t h = hash3(b.seed, f.side, bay, 5);
                if (k == Bay::FactoryGate) addPoi(m, yaw + PI, N::PoiKind::FactoryGate, int(i));
                else if (k == Bay::Door && h % 3 == 0) addPoi(m, yaw + PI, N::PoiKind::TavernDoor, int(i));
                else if (k == Bay::Shop && h % 2 == 0) addPoi(m, yaw + PI, N::PoiKind::WorkshopDoor, int(i));
            }
        }
    }
    for (const CityProp& pr : plan.props) {
        const Vec2 q{pr.pos.x, pr.pos.z};
        switch (pr.kind) {
            case CityPropKind::GasLamp: addPoi(q, pr.yaw, N::PoiKind::LampPost, -1); break;
            case CityPropKind::Bench: addPoi(q + Vec2{std::sin(pr.yaw), std::cos(pr.yaw)} * 0.7f, pr.yaw, N::PoiKind::Bench, -1); break;
            case CityPropKind::MarketStall: addPoi(q + Vec2{std::sin(pr.yaw), std::cos(pr.yaw)} * 1.9f, pr.yaw + PI, N::PoiKind::MarketStall, -1); break;
            case CityPropKind::GuardPost: addPoi(q + Vec2{std::sin(pr.yaw), std::cos(pr.yaw)} * 1.4f, pr.yaw, N::PoiKind::GuardPost, -1); break;
            case CityPropKind::TramStop: addPoi(q - Vec2{std::sin(pr.yaw), std::cos(pr.yaw)} * 0.9f, pr.yaw, N::PoiKind::TramStop, -1); break;
            default: break;
        }
    }
    // attach: split the nearest sidewalk edge at the projection (doors, stops) or pick the nearest clear node
    for (N::Poi& poi : nav.pois) {
        const bool onWalk = poi.kind == N::PoiKind::TavernDoor || poi.kind == N::PoiKind::WorkshopDoor || poi.kind == N::PoiKind::FactoryGate ||
                            poi.kind == N::PoiKind::TramStop || poi.kind == N::PoiKind::LampPost;
        if (onWalk) {
            int bestE = -1;
            float bd = 1e9f;
            Vec2 bp;
            for (size_t e = 0; e < nav.edges.size(); ++e) {
                const N::Edge& ed = nav.edges[e];
                if (ed.kind != N::EdgeKind::Sidewalk) continue;
                const Vec2 a = nav.nodes[size_t(ed.a)].pos, b = nav.nodes[size_t(ed.b)].pos;
                const Vec2 ab = b - a;
                const float t = std::clamp(dot(poi.pos - a, ab) / std::max(dot(ab, ab), 1e-6f), 0.0f, 1.0f);
                const Vec2 q = a + ab * t;
                const float d = length(poi.pos - q);
                if (d < bd && d < 9.0f && clear(poi.pos, q)) bd = d, bestE = int(e), bp = q;
            }
            if (bestE >= 0) {
                const N::NodeKind nk = poi.kind == N::PoiKind::TramStop ? N::NodeKind::TramStop : N::NodeKind::Sidewalk;
                const int n = node(bp, nk);
                const int b = nav.edges[size_t(bestE)].b;
                const float w = nav.edges[size_t(bestE)].width;
                nav.edges[size_t(bestE)].b = n;
                edge(n, b, w, N::EdgeKind::Sidewalk);
                if (poi.kind == N::PoiKind::TavernDoor || poi.kind == N::PoiKind::WorkshopDoor) {
                    const int d = node(poi.pos, N::NodeKind::Door);
                    edge(d, n, 1.4f, N::EdgeKind::Stairs);
                    poi.node = d;
                } else {
                    poi.node = n;
                }
                continue;
            }
        }
        float bd = 1e9f;
        for (size_t n = 0; n < nav.nodes.size(); ++n) {
            const float d = length(nav.nodes[n].pos - poi.pos);
            if (d < bd && d < 40.0f && clear(poi.pos, nav.nodes[n].pos)) bd = d, poi.node = int(n);
        }
    }
    return nav;
}

}  // namespace game
