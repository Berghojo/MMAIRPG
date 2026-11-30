#include "game/content/city_layouts.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "engine/core/rng.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/interior.hpp"

namespace game {
using namespace mm;

namespace {

struct JVal {
    enum Kind { Null, Bool, Num, Str, Arr, Obj };
    Kind kind = Null;
    double num = 0.0;
    std::string str;
    std::vector<JVal> arr;
    std::map<std::string, JVal> obj;

    const JVal* get(const std::string& k) const {
        if (kind != Obj) return nullptr;
        auto it = obj.find(k);
        return it == obj.end() ? nullptr : &it->second;
    }
    const JVal* at(size_t i) const { return (kind == Arr && i < arr.size()) ? &arr[i] : nullptr; }
    float asFloat(float def = 0.0f) const { return kind == Num ? float(num) : def; }
    int asInt(int def = 0) const { return kind == Num ? int(std::lround(num)) : def; }
    bool asBool(bool def = false) const { return kind == Bool ? (num != 0.0) : def; }
    std::string asStr() const { return kind == Str ? str : std::string(); }
};

struct JParser {
    const char* s;
    size_t n;
    size_t i = 0;

    void ws() {
        while (i < n && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    }
    bool eat(char c) {
        ws();
        if (i < n && s[i] == c) {
            ++i;
            return true;
        }
        return false;
    }
    bool parseStr(std::string& out) {
        if (!eat('"')) return false;
        out.clear();
        while (i < n) {
            const char c = s[i++];
            if (c == '"') return true;
            if (c == '\\' && i < n) {
                const char esc = s[i++];
                if (esc == 'n') out.push_back('\n');
                else if (esc == 'r') out.push_back('\r');
                else if (esc == 't') out.push_back('\t');
                else out.push_back(esc);
            } else {
                out.push_back(c);
            }
        }
        return false;
    }
    bool parseVal(JVal& out) {
        ws();
        if (i >= n) return false;
        const char ch = s[i];
        if (ch == '"') {
            out.kind = JVal::Str;
            return parseStr(out.str);
        }
        if (ch == '{') {
            out.kind = JVal::Obj;
            ++i;
            if (eat('}')) return true;
            while (true) {
                std::string key;
                if (!parseStr(key) || !eat(':')) return false;
                JVal val;
                if (!parseVal(val)) return false;
                out.obj.emplace(std::move(key), std::move(val));
                if (eat('}')) return true;
                if (!eat(',')) return false;
            }
        }
        if (ch == '[') {
            out.kind = JVal::Arr;
            ++i;
            if (eat(']')) return true;
            while (true) {
                JVal item;
                if (!parseVal(item)) return false;
                out.arr.push_back(std::move(item));
                if (eat(']')) return true;
                if (!eat(',')) return false;
            }
        }
        if (ch == 't' && i + 4 <= n && std::memcmp(s + i, "true", 4) == 0) {
            i += 4;
            out.kind = JVal::Bool;
            out.num = 1.0;
            return true;
        }
        if (ch == 'f' && i + 5 <= n && std::memcmp(s + i, "false", 5) == 0) {
            i += 5;
            out.kind = JVal::Bool;
            out.num = 0.0;
            return true;
        }
        if (ch == 'n' && i + 4 <= n && std::memcmp(s + i, "null", 4) == 0) {
            i += 4;
            out.kind = JVal::Null;
            return true;
        }
        if (ch == '-' || std::isdigit(static_cast<unsigned char>(ch))) {
            char* endPtr = nullptr;
            out.num = std::strtod(s + i, &endPtr);
            if (endPtr == s + i) return false;
            i = size_t(endPtr - s);
            out.kind = JVal::Num;
            return true;
        }
        return false;
    }
};

bool loadJsonFile(const std::string& path, JVal& out) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const std::streamsize sz = in.tellg();
    if (sz <= 0) return false;
    in.seekg(0, std::ios::beg);
    std::string text(size_t(sz), '\0');
    if (!in.read(text.data(), sz)) return false;
    JParser p{text.data(), text.size(), 0};
    return p.parseVal(out);
}

Rect readRect(const JVal* v, Vec2 off) {
    if (!v || v->kind != JVal::Arr || v->arr.size() < 4) return {};
    return {v->arr[0].asFloat() + off.x, v->arr[1].asFloat() + off.y, v->arr[2].asFloat() + off.x, v->arr[3].asFloat() + off.y};
}

StreetKind parseStreetKind(const std::string& s) {
    if (s == "Ring") return StreetKind::Ring;
    if (s == "Avenue") return StreetKind::Avenue;
    if (s == "Lane") return StreetKind::Lane;
    return StreetKind::Street;
}

BlockKind parseBlockKind(const std::string& s) {
    if (s == "Factory") return BlockKind::Factory;
    if (s == "Plaza") return BlockKind::Plaza;
    if (s == "Yard") return BlockKind::Yard;
    return BlockKind::Perimeter;
}

BuildingKind parseBuildingKind(const std::string& s) {
    if (s == "Factory") return BuildingKind::Factory;
    if (s == "Gatehouse") return BuildingKind::Gatehouse;
    return BuildingKind::Tenement;
}

RoofKind parseRoofKind(const std::string& s) {
    if (s == "Mansard") return RoofKind::Mansard;
    if (s == "Gable") return RoofKind::Gable;
    if (s == "Sawtooth") return RoofKind::Sawtooth;
    if (s == "Dome") return RoofKind::Dome;
    return RoofKind::Flat;
}

bool parsePropKind(const std::string& s, CityPropKind& out) {
    if (s == "GasLamp") return out = CityPropKind::GasLamp, true;
    if (s == "SteamVent") return out = CityPropKind::SteamVent, true;
    if (s == "Bench") return out = CityPropKind::Bench, true;
    if (s == "MarketStall") return out = CityPropKind::MarketStall, true;
    if (s == "Bollard") return out = CityPropKind::Bollard, true;
    if (s == "Crates") return out = CityPropKind::Crates, true;
    if (s == "Monument") return out = CityPropKind::Monument, true;
    if (s == "TramStop") return out = CityPropKind::TramStop, true;
    if (s == "GuardPost") return out = CityPropKind::GuardPost, true;
    if (s == "DeadTree") return out = CityPropKind::DeadTree, true;
    if (s == "SlagHeap") return out = CityPropKind::SlagHeap, true;
    if (s == "PipeBridge") return out = CityPropKind::PipeBridge, true;
    if (s == "WaterTank") return out = CityPropKind::WaterTank, true;
    if (s == "Chimney") return out = CityPropKind::Chimney, true;
    if (s == "HeroStatue") return out = CityPropKind::HeroStatue, true;
    if (s == "AetherOrrery") return out = CityPropKind::AetherOrrery, true;
    if (s == "HarborShip") return out = CityPropKind::HarborShip, true;
    if (s == "HarborCrane") return out = CityPropKind::HarborCrane, true;
    if (s == "PierDeck") return out = CityPropKind::PierDeck, true;
    if (s == "Banner") return out = CityPropKind::Banner, true;
    if (s == "Windmill") return out = CityPropKind::Windmill, true;
    if (s == "ElevatorPavilion") return out = CityPropKind::ElevatorPavilion, true;
    if (s == "GrandCathedral") return out = CityPropKind::GrandCathedral, true;
    if (s == "StoneViaduct") return out = CityPropKind::StoneViaduct, true;
    if (s == "TriumphalArch") return out = CityPropKind::TriumphalArch, true;
    if (s == "FoundryReactor") return out = CityPropKind::FoundryReactor, true;
    if (s == "ObservatoryDome") return out = CityPropKind::ObservatoryDome, true;
    if (s == "ClockCitadel") return out = CityPropKind::ClockCitadel, true;
    if (s == "DrydockGantry") return out = CityPropKind::DrydockGantry, true;
    return false;
}

std::pair<Vec2, float> findDrySite(const Heightfield& hfIn, Vec2 near, float half, bool coastal) {
    Heightfield hf = hfIn;
    hf.plateau = {};
    constexpr float MAX_GROUND = 55.0f;
    Vec2 best = near, fallback = near;
    float bestScore = 1e9f, bestY = 6.0f, fallbackWet = 2.0f, fallbackY = 6.0f;
    std::vector<float> siteH;
    auto evaluate = [&](Vec2 c, float dist) {
        siteH.clear();
        int wet = 0, total = 0;
        const bool needWet = bestScore >= 1e9f;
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
    for (int gz = -9; gz <= 9; ++gz)
        for (int gx = -9; gx <= 9; ++gx) {
            const Vec2 c{near.x + float(gx) * 40.0f, near.y + float(gz) * 40.0f};
            if (length(c - near) <= 380.0f) evaluate(c, length(c - near));
        }
    for (float r = 440.0f; r <= 2000.0f; r += 80.0f) {
        if (bestScore < 1e9f) break;
        const int n = int(std::ceil(2.0f * PI * r / 80.0f));
        for (int k = 0; k < n; ++k) {
            const float a = float(k) / float(n) * 2.0f * PI;
            evaluate({near.x + std::cos(a) * r, near.y + std::sin(a) * r}, r);
        }
    }
    if (bestScore >= 1e9f) best = fallback, bestY = fallbackY;
    const float gy = coastal ? std::clamp(bestY, 3.8f, 4.8f) : std::max(bestY, 6.0f);
    return {best, gy};
}

void emitCityLightsAndSteam(CityPlan& p, int theme, uint32_t seed) {
    const Vec3 gas{3.2f, 1.984f, 0.96f};
    for (const CityProp& pr : p.props) {
        switch (pr.kind) {
            case CityPropKind::GasLamp: {
                const Vec3 arm{std::sin(pr.yaw) * 0.55f, 0, std::cos(pr.yaw) * 0.55f};
                p.lights.push_back({pr.pos + arm + Vec3{0, 3.75f, 0}, 11.0f, gas, 0.12f, CityLight::GasLamp});
                break;
            }
            case CityPropKind::SteamVent:
                p.steam.push_back({pr.pos + Vec3{0, 0.05f, 0}, {0, 1, 0}, 0.8f});
                break;
            case CityPropKind::Chimney:
                p.steam.push_back({pr.pos + Vec3{0, pr.scale + 0.5f, 0}, {0, 1, 0}, 3.0f});
                break;
            case CityPropKind::PipeBridge: {
                const Vec3 d = pr.yaw == 0 ? Vec3{0, -0.3f, 1} : Vec3{1, -0.3f, 0};
                if (pr.seed % 3 == 0) p.steam.push_back({pr.pos + Vec3{0, 0.3f, 0}, normalize(d), 0.35f});
                break;
            }
            case CityPropKind::Monument:
                p.lights.push_back({pr.pos + Vec3{0, 5.4f, 0}, 14.0f, Vec3{4.0f, 1.8f, 0.6f}, 0.45f, CityLight::Furnace});
                break;
            case CityPropKind::AetherOrrery:
                p.lights.push_back({pr.pos + Vec3{0, 6.6f, 0}, 14.0f, Vec3{0.42f, 1.15f, 1.95f}, 0.18f, CityLight::GasLamp});
                break;
            case CityPropKind::GrandCathedral:
                p.lights.push_back({pr.pos + Vec3{0, 19.5f, 0}, 18.0f, Vec3{3.6f, 2.3f, 1.1f}, 0.08f, CityLight::GasLamp});
                break;
            case CityPropKind::FoundryReactor:
                p.lights.push_back({pr.pos + Vec3{0, 6.5f, 0}, 16.0f, Vec3{4.2f, 1.7f, 0.4f}, 0.4f, CityLight::Furnace});
                p.steam.push_back({pr.pos + Vec3{10.5f, 41.5f, -9.5f}, {0, 1, 0}, 3.2f});
                p.steam.push_back({pr.pos + Vec3{-10.5f, 41.5f, 9.5f}, {0, 1, 0}, 3.2f});
                break;
            case CityPropKind::ObservatoryDome:
                p.lights.push_back({pr.pos + Vec3{0, 30.5f, 0}, 15.0f, Vec3{0.55f, 1.35f, 2.25f}, 0.15f, CityLight::GasLamp});
                break;
            case CityPropKind::ClockCitadel:
                p.lights.push_back({pr.pos + Vec3{0, 34.0f, 0}, 14.0f, gas, 0.06f, CityLight::GasLamp});
                break;
            case CityPropKind::PierDeck:
                p.lights.push_back({pr.pos + Vec3{0, 3.25f, 17.0f}, 12.0f, gas, 0.15f, CityLight::GasLamp});
                break;
            case CityPropKind::GuardPost:
                p.lights.push_back({pr.pos + Vec3{0, 2.6f, 0}, 7.0f, gas * 0.6f, 0.15f, CityLight::GasLamp});
                break;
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
                                        shop ? Vec3{2.0f, 1.25f, 0.6f} : Vec3{1.1f, 0.7f, 0.35f}, 0.05f,
                                        shop ? CityLight::Shop : CityLight::Window});
                }
            }
        }
    }
    (void)theme;
    (void)seed;
}

float roomLampRadius(const BuildingInterior& in, const Furniture& lamp) {
    const int room = in.roomAt(lamp.pos.x, lamp.pos.z);
    if (room < 0) return 5.5f;
    const Rect& r = in.rooms[size_t(room)].r;
    return std::min(5.5f, 0.5f * std::hypot(r.width(), r.depth()) + 1.0f);
}

void populateCityPlanFromJson(const JVal& root, Vec2 offset, float groundY, uint32_t seed, bool openGates, bool coastal, CityPlan& p) {
    p = {};
    p.seed = seed;
    p.theme = root.get("theme") ? root.get("theme")->asInt(0) : 0;
    p.groundY = groundY;
    p.bounds = readRect(root.get("bounds"), offset);
    p.inner = readRect(root.get("inner"), offset);
    p.plaza = readRect(root.get("plaza"), offset);

    p.plateau = {p.bounds.x0 - 8.0f, p.bounds.z0 - 8.0f, p.bounds.x1 + 8.0f, p.bounds.z1 + 8.0f, groundY, 70.0f};
    if (const JVal* plat = root.get("plateau")) {
        p.plateau.mode = plat->get("mode") ? plat->get("mode")->asFloat(0.0f) : 0.0f;
        p.plateau.tierStep = plat->get("tierStep") ? plat->get("tierStep")->asFloat(0.0f) : 0.0f;
        p.plateau.tierSpan = plat->get("tierSpan") ? plat->get("tierSpan")->asFloat(88.0f) : 88.0f;
        p.plateau.crossAmp = plat->get("crossAmp") ? plat->get("crossAmp")->asFloat(0.0f) : 0.0f;
        p.plateau.dirX = plat->get("dirX") ? plat->get("dirX")->asFloat(0.0f) : 0.0f;
        p.plateau.dirZ = plat->get("dirZ") ? plat->get("dirZ")->asFloat(1.0f) : 1.0f;
        p.plateau.focusX = (plat->get("focusX") ? plat->get("focusX")->asFloat(0.0f) : 0.0f) + offset.x;
        p.plateau.focusZ = (plat->get("focusZ") ? plat->get("focusZ")->asFloat(0.0f) : 0.0f) + offset.y;
    }

    if (const JVal* lx = root.get("linesX"))
        for (const JVal& v : lx->arr) p.linesX.push_back(v.asFloat() + offset.x);
    if (const JVal* lz = root.get("linesZ"))
        for (const JVal& v : lz->arr) p.linesZ.push_back(v.asFloat() + offset.y);

    if (const JVal* sts = root.get("streets"))
        for (const JVal& s : sts->arr) {
            CityStreet cs;
            cs.r = {s.get("x0")->asFloat() + offset.x, s.get("z0")->asFloat() + offset.y, s.get("x1")->asFloat() + offset.x, s.get("z1")->asFloat() + offset.y};
            cs.kind = parseStreetKind(s.get("kind") ? s.get("kind")->asStr() : "");
            cs.alongX = s.get("alongX") ? s.get("alongX")->asBool(true) : true;
            cs.sidewalk = s.get("sidewalk") ? s.get("sidewalk")->asFloat(2.5f) : 2.5f;
            cs.tram = s.get("tram") ? s.get("tram")->asBool(false) : false;
            p.streets.push_back(cs);
        }

    if (const JVal* blks = root.get("blocks"))
        for (const JVal& b : blks->arr) {
            CityBlock cb;
            cb.r = {b.get("x0")->asFloat() + offset.x, b.get("z0")->asFloat() + offset.y, b.get("x1")->asFloat() + offset.x, b.get("z1")->asFloat() + offset.y};
            cb.kind = parseBlockKind(b.get("kind") ? b.get("kind")->asStr() : "");
            p.blocks.push_back(cb);
        }

    if (const JVal* ds = root.get("dungeonSite")) {
        p.dungeonSite.pos = {ds->get("x")->asFloat() + offset.x, ds->get("z")->asFloat() + offset.y};
        p.dungeonSite.yaw = ds->get("yaw") ? ds->get("yaw")->asFloat(0.0f) : 0.0f;
        p.dungeonSite.area = readRect(ds->get("area"), offset);
    }

    if (const JVal* blds = root.get("buildings"))
        for (const JVal& b : blds->arr) {
            CityBuilding cb;
            cb.r = {b.get("x0")->asFloat() + offset.x, b.get("z0")->asFloat() + offset.y, b.get("x1")->asFloat() + offset.x, b.get("z1")->asFloat() + offset.y};
            cb.kind = parseBuildingKind(b.get("kind") ? b.get("kind")->asStr() : "");
            cb.roof = parseRoofKind(b.get("roof") ? b.get("roof")->asStr() : "");
            cb.storeys = b.get("storeys") ? b.get("storeys")->asInt(4) : 4;
            cb.style = b.get("style") ? b.get("style")->asInt(0) : 0;
            cb.ridgeAlongX = b.get("ridgeAlongX") ? b.get("ridgeAlongX")->asBool(true) : true;
            cb.chimneys = b.get("chimneys") ? b.get("chimneys")->asInt(1) : 1;
            cb.turrets = uint8_t(b.get("turrets") ? b.get("turrets")->asInt(0) : 0);
            cb.spire = b.get("spire") ? b.get("spire")->asBool(false) : false;
            cb.tower = b.get("tower") ? b.get("tower")->asFloat(0.0f) : 0.0f;
            cb.clock = b.get("clock") ? b.get("clock")->asBool(false) : false;
            cb.street = uint8_t(b.get("street") ? b.get("street")->asInt(15) : 15);
            cb.height = b.get("height") ? b.get("height")->asFloat(CityPlan::GROUND_STOREY + float(cb.storeys - 1) * CityPlan::STOREY)
                                        : (CityPlan::GROUND_STOREY + float(cb.storeys - 1) * CityPlan::STOREY);
            cb.seed = hash2(seed ^ 0xb1du, int(cb.r.x0 * 8), int(cb.r.z0 * 8));
            float hi = groundY;
            for (int gx = 0; gx < 4; ++gx)
                for (int gz = 0; gz < 4; ++gz) {
                    const float sx = cb.r.x0 + cb.r.width() * float(gx) / 3.0f;
                    const float sz = cb.r.z0 + cb.r.depth() * float(gz) / 3.0f;
                    hi = std::max(hi, p.groundAt(sx, sz));
                }
            cb.baseY = hi + 0.04f;
            p.buildings.push_back(cb);
        }

    if (const JVal* gts = root.get("gates"))
        for (const JVal& g : gts->arr) {
            CityGate cg;
            cg.pos = {g.get("x")->asFloat() + offset.x, g.get("z")->asFloat() + offset.y};
            cg.yaw = g.get("yaw") ? g.get("yaw")->asFloat(0.0f) : 0.0f;
            cg.width = g.get("width") ? g.get("width")->asFloat(14.0f) : 14.0f;
            p.gates.push_back(cg);
        }

    if (p.gates.size() >= 4) {
        const float aX = p.gates[0].pos.x;
        const float aZ = p.gates[1].pos.y;
        const float gw = 14.0f;
        if (coastal) {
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
        if (!openGates)
            for (const CityGate& g : p.gates)
                p.walls.push_back(g.yaw == 0 ? Rect{g.pos.x - gw / 2, g.pos.y - CityPlan::WALL / 2, g.pos.x + gw / 2, g.pos.y + CityPlan::WALL / 2}
                                             : Rect{g.pos.x - CityPlan::WALL / 2, g.pos.y - gw / 2, g.pos.x + CityPlan::WALL / 2, g.pos.y + gw / 2});
        for (const CityGate& g : p.gates) {
            const Vec2 along = g.yaw == 0 ? Vec2{1, 0} : Vec2{0, 1};
            const Vec2 inward = g.yaw == 0 ? Vec2{0, g.pos.y < offset.y ? 1.0f : -1.0f} : Vec2{g.pos.x < offset.x ? 1.0f : -1.0f, 0};
            for (float s : {-1.0f, 1.0f}) {
                const Vec2 q = g.pos + along * (s * (g.width / 2 + 1.6f)) + inward * 3.4f;
                p.props.push_back({CityPropKind::GuardPost, {q.x, p.groundAt(q.x, q.y), q.y}, std::atan2(inward.x, inward.y), 1, hash2(seed, int(q.x), int(q.y)), 0.9f});
            }
        }
    }

    if (const JVal* prs = root.get("props"))
        for (const JVal& pr : prs->arr) {
            CityPropKind pk{};
            if (!pr.get("kind") || !parsePropKind(pr.get("kind")->asStr(), pk)) continue;
            const float px = pr.get("x")->asFloat() + offset.x;
            const float pz = pr.get("z")->asFloat() + offset.y;
            const float yOff = pr.get("yOffset") ? pr.get("yOffset")->asFloat(0.0f) : 0.0f;
            const float py = (pk == CityPropKind::HarborShip && coastal) ? 0.0f : (p.groundAt(px, pz) + yOff);
            const float yaw = pr.get("yaw") ? pr.get("yaw")->asFloat(0.0f) : 0.0f;
            const float sc = pr.get("scale") ? pr.get("scale")->asFloat(1.0f) : 1.0f;
            const float rad = pr.get("radius") ? pr.get("radius")->asFloat(0.0f) : 0.0f;
            p.props.push_back({pk, {px, py, pz}, yaw, sc, hash2(seed, int(px * 4), int(pz * 4)), rad});
        }

    if (const JVal* brs = root.get("bridges"))
        for (const JVal& br : brs->arr) {
            const JVal* a = br.get("a");
            const JVal* b = br.get("b");
            if (!a || !b || a->arr.size() < 3 || b->arr.size() < 3) continue;
            p.bridges.push_back({{a->arr[0].asFloat() + offset.x, groundY + a->arr[1].asFloat(), a->arr[2].asFloat() + offset.y},
                                 {b->arr[0].asFloat() + offset.x, groundY + b->arr[1].asFloat(), b->arr[2].asFloat() + offset.y}});
        }

    if (const JVal* airs = root.get("airships"))
        for (const JVal& ar : airs->arr) {
            const JVal* pos = ar.get("pos");
            if (!pos || pos->arr.size() < 3) continue;
            const float ax = pos->arr[0].asFloat() + offset.x;
            const float ay = pos->arr[1].asFloat() + p.groundAt(ax, pos->arr[2].asFloat() + offset.y);
            const float az = pos->arr[2].asFloat() + offset.y;
            const float yaw = ar.get("yaw") ? ar.get("yaw")->asFloat(0.0f) : 0.0f;
            const uint32_t as = uint32_t(ar.get("seed") ? ar.get("seed")->asInt(1) : 1);
            p.airships.push_back({{ax, ay, az}, yaw, as ^ seed});
        }

    if (const JVal* sp = root.get("spawn"); sp && sp->kind == JVal::Arr && sp->arr.size() >= 2)
        p.spawn = {sp->arr[0].asFloat() + offset.x, sp->arr[1].asFloat() + offset.y};
    p.spawnYaw = root.get("spawnYaw") ? root.get("spawnYaw")->asFloat(0.0f) : 0.0f;

    p.buildGrid();
    const Vec3 lampCol = p.theme == 4 ? Vec3{0.55f, 1.35f, 2.25f} : Vec3{2.2f, 1.364f, 0.66f};
    for (int i = 0; i < int(p.buildings.size()); ++i) {
        p.interiors.push_back(planInterior(p, i));
        const BuildingInterior& in = p.interiors.back();
        const float by = p.buildings[size_t(i)].baseY;
        for (const Furniture& f : in.furniture)
            if (f.kind == FurnitureKind::Lamp)
                p.lights.push_back({{f.pos.x, by + f.pos.y - 0.75f, f.pos.z}, roomLampRadius(in, f), lampCol, 0.06f, CityLight::Window});
        for (const Furniture& f : in.upperFurniture)
            if (f.kind == FurnitureKind::Lamp)
                p.lights.push_back({{f.pos.x, by + f.pos.y - 0.75f, f.pos.z}, 5.5f, lampCol, 0.06f, CityLight::Window});
    }
    p.buildGrid();
    p.buildReach();
    emitCityLightsAndSteam(p, p.theme, seed);
}

Vec2 natureSiteNear(const Heightfield& hf, Vec2 near, float half) {
    Vec2 best = near;
    float bestScore = 1e9f;
    std::vector<float> h;
    for (int gz = -8; gz <= 8; ++gz)
        for (int gx = -8; gx <= 8; ++gx) {
            const Vec2 c{near.x + float(gx) * 60.0f, near.y + float(gz) * 60.0f};
            if (length(c - near) > 480.0f) continue;
            h.clear();
            int wet = 0;
            for (float z = -half; z <= half; z += 30)
                for (float x = -half; x <= half; x += 30) {
                    const float y = hf.naturalHeight(c.x + x, c.y + z, 6);
                    wet += y < 2.0f;
                    h.push_back(y);
                }
            std::sort(h.begin(), h.end());
            const float p10 = h[h.size() / 10], p50 = h[h.size() / 2], p90 = h[h.size() * 9 / 10];
            const float score = float(wet) * 10.0f + std::max(0.0f, p50 - 40.0f) + std::max(0.0f, p90 - p10 - 45.0f) + length(c - near) * 0.004f;
            if (score < bestScore) bestScore = score, best = c;
        }
    return best;
}

}

bool loadHandPlacedCity(MapId id, const Heightfield& hf, uint32_t seed, Vec2 near, bool openGates, CityPlan& out) {
    const std::string path = resolveAssetPath(std::string("layouts/") + mapInfo(id).key + ".json");
    if (path.empty()) return false;
    JVal root;
    if (!loadJsonFile(path, root)) return false;
    const Rect b = readRect(root.get("bounds"), {0, 0});
    const float half = std::max(b.width(), b.depth()) * 0.5f;
    const bool coastal = id == MapId::Hafenviertel;
    const auto [siteCenter, groundY] = findDrySite(hf, near, half, coastal);
    populateCityPlanFromJson(root, siteCenter, groundY, seed, openGates, coastal, out);
    return true;
}

bool loadHandPlacedNature(MapId id, const Heightfield& hfIn, uint32_t worldSeed, MapPlan& out) {
    const std::string path = resolveAssetPath("layouts/aussenbezirk.json");
    if (path.empty()) return false;
    JVal root;
    if (!loadJsonFile(path, root)) return false;
    out = {};
    out.id = id;
    out.seed = worldSeed;
    out.hf = hfIn;
    out.hf.seed = worldSeed ^ mapInfo(id).salt;
    const float half = 480.0f;
    const Vec2 centre = natureSiteNear(out.hf, {220.0f, -170.0f}, 240.0f);
    out.bounds = {centre.x - half, centre.y - half, centre.x + half, centre.y + half};
    out.forestBelt = 90.0f;
    out.calmMargin = 25.0f;

    Vec2 farm = centre;
    float farmY = 10.0f, best = 1e9f;
    for (int gz = -7; gz <= 7; ++gz)
        for (int gx = -7; gx <= 7; ++gx) {
            const Vec2 c{centre.x + float(gx) * 20.0f, centre.y + float(gz) * 20.0f};
            float lo = 1e9f, hi = -1e9f, sum = 0.0f;
            for (int j = -2; j <= 2; ++j)
                for (int i = -2; i <= 2; ++i) {
                    const float y = out.hf.naturalHeight(c.x + float(i) * 15.0f, c.y + float(j) * 15.0f, 6);
                    lo = std::min(lo, y), hi = std::max(hi, y), sum += y;
                }
            if (lo < 4.0f || hi > 58.0f) continue;
            const float score = (hi - lo) + length(c - centre) * 0.02f;
            if (score < best) best = score, farm = c, farmY = sum / 25.0f;
        }
    populateCityPlanFromJson(root, farm, std::max(farmY, 4.5f), worldSeed ^ 0xfa3du, true, false, out.city);
    out.hf.plateau = out.city.plateau;
    for (CityProp& pr : out.city.props) {
        if (pr.kind != CityPropKind::Windmill) continue;
        const float my = out.hf.height(pr.pos.x, pr.pos.z);
        pr.pos.y = my - 0.4f;
        out.vegetationClear.push_back({pr.pos.x - 8.0f, pr.pos.z - 8.0f, pr.pos.x + 8.0f, pr.pos.z + 8.0f});
    }
    out.city.buildGrid();
    out.city.buildReach();
    out.vegetationClear.push_back({out.city.bounds.x0 - 8.0f, out.city.bounds.z0 - 8.0f, out.city.bounds.x1 + 8.0f, out.city.bounds.z1 + 8.0f});
    out.lights = out.city.lights;
    out.steam = out.city.steam;
    return true;
}

}
