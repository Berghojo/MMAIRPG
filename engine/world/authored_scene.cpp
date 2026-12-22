#include "engine/world/authored_scene.hpp"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <fstream>
#include <sstream>
#include <unordered_map>

#include "engine/gfx/image.hpp"

namespace mm {

namespace {

struct JsonValue {
    enum Type { Null, Bool, Number, String, Array, Object };
    Type type = Null;
    bool b = false;
    double n = 0.0;
    std::string s;
    std::vector<JsonValue> arr;
    std::unordered_map<std::string, JsonValue> obj;

    const JsonValue* get(const char* key) const {
        if (type != Object) return nullptr;
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    }
};

struct Parser {
    const std::string& src;
    size_t pos = 0;

    void skipWs() {
        while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) ++pos;
    }

    bool consume(char c) {
        skipWs();
        if (pos < src.size() && src[pos] == c) {
            ++pos;
            return true;
        }
        return false;
    }

    bool parseString(std::string& out) {
        if (!consume('"')) return false;
        out.clear();
        while (pos < src.size()) {
            const char c = src[pos++];
            if (c == '"') return true;
            if (c == '\\' && pos < src.size()) {
                const char e = src[pos++];
                if (e == 'n') out.push_back('\n');
                else if (e == 't') out.push_back('\t');
                else if (e == 'r') out.push_back('\r');
                else out.push_back(e);
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parseValue(JsonValue& out) {
        skipWs();
        if (pos >= src.size()) return false;
        const char c = src[pos];
        if (c == '"') {
            out.type = JsonValue::String;
            return parseString(out.s);
        }
        if (c == '{') {
            ++pos;
            out.type = JsonValue::Object;
            if (consume('}')) return true;
            while (pos < src.size()) {
                std::string k;
                if (!parseString(k)) return false;
                if (!consume(':')) return false;
                JsonValue v;
                if (!parseValue(v)) return false;
                out.obj.emplace(std::move(k), std::move(v));
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
            return false;
        }
        if (c == '[') {
            ++pos;
            out.type = JsonValue::Array;
            if (consume(']')) return true;
            while (pos < src.size()) {
                JsonValue v;
                if (!parseValue(v)) return false;
                out.arr.push_back(std::move(v));
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
            return false;
        }
        if (src.compare(pos, 4, "true") == 0) {
            pos += 4;
            out.type = JsonValue::Bool;
            out.b = true;
            return true;
        }
        if (src.compare(pos, 5, "false") == 0) {
            pos += 5;
            out.type = JsonValue::Bool;
            out.b = false;
            return true;
        }
        if (src.compare(pos, 4, "null") == 0) {
            pos += 4;
            out.type = JsonValue::Null;
            return true;
        }
        const char* start = src.c_str() + pos;
        char* endPtr = nullptr;
        const double v = std::strtod(start, &endPtr);
        if (endPtr == start) return false;
        pos = size_t(endPtr - src.c_str());
        out.type = JsonValue::Number;
        out.n = v;
        return true;
    }
};

std::string strOr(const JsonValue& o, const char* k, const std::string& def = {}) {
    const JsonValue* v = o.get(k);
    return (v && v->type == JsonValue::String) ? v->s : def;
}

float floatOr(const JsonValue& o, const char* k, float def = 0.0f) {
    const JsonValue* v = o.get(k);
    return (v && v->type == JsonValue::Number) ? float(v->n) : def;
}

bool boolOr(const JsonValue& o, const char* k, bool def = false) {
    const JsonValue* v = o.get(k);
    return (v && v->type == JsonValue::Bool) ? v->b : def;
}

Vec3 vec3Or(const JsonValue& o, const char* k, Vec3 def = {}) {
    const JsonValue* v = o.get(k);
    if (!v || v->type != JsonValue::Array || v->arr.size() < 3) return def;
    return {float(v->arr[0].n), float(v->arr[1].n), float(v->arr[2].n)};
}

float numberAt(const JsonValue& arr, size_t i, float def = 0.0f) {
    return i < arr.arr.size() && arr.arr[i].type == JsonValue::Number ? float(arr.arr[i].n) : def;
}

void parseNavGraph(const JsonValue& root, AuthoredScene& out) {
    const JsonValue* nav = root.get("nav");
    if (!nav) return;
    if (const JsonValue* nodes = nav->get("nodes"); nodes && nodes->type == JsonValue::Array) {
        out.navNodes.reserve(nodes->arr.size());
        for (const JsonValue& n : nodes->arr)
            out.navNodes.push_back({{numberAt(n, 0), numberAt(n, 1), numberAt(n, 2)}, int(numberAt(n, 3))});
    }
    if (const JsonValue* edges = nav->get("edges"); edges && edges->type == JsonValue::Array) {
        out.navEdges.reserve(edges->arr.size());
        for (const JsonValue& e : edges->arr) {
            const AuthoredNavEdge edge{int(numberAt(e, 0)), int(numberAt(e, 1)), numberAt(e, 2, 2.0f), int(numberAt(e, 3))};
            const int count = int(out.navNodes.size());
            if (edge.a >= 0 && edge.b >= 0 && edge.a < count && edge.b < count && edge.a != edge.b) out.navEdges.push_back(edge);
        }
    }
}

void parseBuildings(const JsonValue& root, AuthoredScene& out) {
    const JsonValue* list = root.get("buildings");
    if (!list || list->type != JsonValue::Array) return;
    for (const JsonValue& bv : list->arr) {
        AuthoredBuilding b;
        b.name = strOr(bv, "name");
        b.use = strOr(bv, "use");
        b.baseY = floatOr(bv, "baseY", 0.0f);
        b.floors = int(floatOr(bv, "floors", 1.0f));
        if (const JsonValue* st = bv.get("storeys"); st && st->type == JsonValue::Array)
            for (const JsonValue& p : st->arr)
                if (p.type == JsonValue::Number) b.storeys.push_back(float(p.n));
        if (b.storeys.empty()) {
            for (int f = 0; f < std::max(1, b.floors); ++f) b.storeys.push_back(b.baseY + (f == 0 ? 0.0f : 4.0f + float(f - 1) * 3.4f));
        }
        const float defaultRoof = b.storeys.back() + (b.floors == 1 ? 4.0f : 3.4f);
        b.roofY = floatOr(bv, "roofY", defaultRoof);
        if (const JsonValue* o = bv.get("outline"); o && o->type == JsonValue::Array)
            for (const JsonValue& p : o->arr) b.outline.push_back({numberAt(p, 0), numberAt(p, 1)});
        if (const JsonValue* s = bv.get("spots"); s && s->type == JsonValue::Array)
            for (const JsonValue& p : s->arr) {
                AuthoredSpot spot;
                spot.pos = {numberAt(p, 0), numberAt(p, 1), numberAt(p, 2)};
                spot.yaw = numberAt(p, 3);
                spot.floor = int(numberAt(p, 4));
                if (p.arr.size() > 5 && p.arr[5].type == JsonValue::String) spot.kind = p.arr[5].s;
                b.spots.push_back(std::move(spot));
            }
        if (const JsonValue* ds = bv.get("doors"); ds && ds->type == JsonValue::Array)
            for (const JsonValue& p : ds->arr)
                b.doors.push_back({{numberAt(p, 0), numberAt(p, 1), numberAt(p, 2)}, {numberAt(p, 3), numberAt(p, 4), numberAt(p, 5)}, int(numberAt(p, 6))});
        if (const JsonValue* ra = bv.get("roofAccess"); ra && ra->type == JsonValue::Array)
            for (const JsonValue& p : ra->arr) b.roofAccessPath.push_back({numberAt(p, 0), numberAt(p, 1), numberAt(p, 2)});
        if (b.outline.size() >= 3) out.buildings.push_back(std::move(b));
    }
}

uint8_t lodFromName(const std::string& s) {
    if (s == "exterior") return LOD_EXTERIOR;
    if (s == "deco") return LOD_DECO;
    if (s == "interior") return LOD_INTERIOR;
    if (s == "shell") return LOD_SHELL;
    return LOD_ALWAYS;
}

void loadPropsBin(const std::string& path, const JsonValue& table, std::vector<AuthoredProp>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return;
    std::vector<char> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    int ver = 1;
    if (data.size() >= 8 && (std::memcmp(data.data(), "MMPZ", 4) == 0 || std::memcmp(data.data(), "MMP2", 4) == 0 || std::memcmp(data.data(), "MMP3", 4) == 0)) {
        if (std::memcmp(data.data(), "MMP3", 4) == 0) ver = 3;
        else if (std::memcmp(data.data(), "MMP2", 4) == 0) ver = 2;
        uint32_t raw = 0;
        std::memcpy(&raw, data.data() + 4, 4);
        std::vector<uint8_t> unpacked;
        if (!inflateZlibData(reinterpret_cast<const uint8_t*>(data.data()) + 8, data.size() - 8, unpacked, raw)) return;
        data.assign(unpacked.begin(), unpacked.end());
    }
    const size_t recSize = ver == 3 ? 52 : (ver == 2 ? 48 : 44);
    const size_t n = data.size() / recSize;
    out.reserve(out.size() + n);
    for (size_t k = 0; k < n; ++k) {
        const char* r = data.data() + k * recSize;
        uint16_t glb = 0;
        float v[10];
        std::memcpy(&glb, r, 2);
        std::memcpy(v, r + 4, sizeof(v));
        if (glb >= table.arr.size()) continue;
        AuthoredProp pr;
        pr.glb = table.arr[glb].s;
        const uint8_t flags = uint8_t(r[2]);
        pr.lod = uint8_t(r[3]);
        pr.collides = (flags & 1) != 0;
        pr.walkable = (flags & 2) != 0;
        pr.castsShadow = (flags & 4) != 0;
        pr.visible = (flags & 8) != 0;
        pr.pos = {v[0], v[1], v[2]};
        pr.rotEuler = {0.0f, v[3], 0.0f};
        pr.scale = {v[4], v[5], v[6]};
        pr.anchor = {v[7], v[8], v[9]};
        if (ver == 3) {
            int32_t bld = -1;
            int8_t st = -1;
            std::memcpy(&bld, r + 44, 4);
            std::memcpy(&st, r + 48, 1);
            pr.building = bld;
            pr.storey = st;
        } else if (ver == 2) {
            int16_t bld = -1;
            int8_t st = -1;
            std::memcpy(&bld, r + 44, 2);
            std::memcpy(&st, r + 46, 1);
            pr.building = bld;
            pr.storey = st;
        }
        out.push_back(std::move(pr));
    }
}

}  // namespace

bool AuthoredBuilding::containsXZ(float x, float z) const {
    const size_t n = outline.size();
    if (n < 3) return false;
    bool inside = false;
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const Vec2 a = outline[i], b = outline[j];
        if (((a.y > z) != (b.y > z)) && (x < (b.x - a.x) * (z - a.y) / (b.y - a.y) + a.x)) inside = !inside;
    }
    return inside;
}

int AuthoredScene::buildingContaining(Vec3 pos, int& outStorey, float& outFloorY, float& outCeilingY) const {
    outStorey = -1;
    outFloorY = pos.y;
    outCeilingY = pos.y + 4.0f;
    for (size_t i = 0; i < buildings.size(); ++i) {
        const AuthoredBuilding& b = buildings[i];
        if (pos.y < b.baseY - 0.6f || pos.y > b.roofY + 0.4f) continue;
        if (!b.containsXZ(pos.x, pos.z)) continue;
        int storey = 0;
        for (size_t k = 0; k < b.storeys.size(); ++k) {
            if (pos.y >= b.storeys[k] - 0.5f) storey = int(k);
        }
        outStorey = storey;
        outFloorY = b.storeys[size_t(storey)];
        outCeilingY = size_t(storey + 1) < b.storeys.size() ? b.storeys[size_t(storey + 1)] : b.roofY;
        return int(i);
    }
    return -1;
}

bool loadAuthoredScene(const std::string& jsonPath, AuthoredScene& out, std::string* err) {
    std::ifstream f(jsonPath, std::ios::binary);
    if (!f) {
        if (err) *err = "Szene konnte nicht geoeffnet werden: " + jsonPath;
        return false;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    const std::string text = ss.str();
    Parser p{text};
    JsonValue root;
    if (!p.parseValue(root) || root.type != JsonValue::Object) {
        if (err) *err = "Ungueltiges JSON in Szene: " + jsonPath;
        return false;
    }

    out = AuthoredScene{};
    out.id = strOr(root, "id");
    out.name = strOr(root, "name");
    out.motto = strOr(root, "motto");
    out.skybox = strOr(root, "skybox");
    out.navmesh = strOr(root, "navmesh");
    out.sunDir = normalize(vec3Or(root, "sunDir", out.sunDir));
    out.sunColor = vec3Or(root, "sunColor", out.sunColor);
    out.fogColor = vec3Or(root, "fogColor", out.fogColor);
    out.fogDensity = floatOr(root, "fogDensity", out.fogDensity);
    out.ambientBounce = vec3Or(root, "ambientBounce", out.ambientBounce);
    out.iblIntensity = floatOr(root, "iblIntensity", out.iblIntensity);
    out.timeOfDay = floatOr(root, "timeOfDay", out.timeOfDay);
    out.groundY = floatOr(root, "groundY", out.groundY);
    out.playerSpawn = vec3Or(root, "playerSpawn", out.playerSpawn);
    out.spawnYaw = floatOr(root, "spawnYaw", out.spawnYaw);

    if (const JsonValue* b = root.get("bounds"); b && b->type == JsonValue::Array && b->arr.size() >= 4) {
        for (int i = 0; i < 4; ++i) out.bounds[i] = float(b->arr[size_t(i)].n);
    }

    if (const JsonValue* props = root.get("props"); props && props->type == JsonValue::Array) {
        out.props.reserve(props->arr.size());
        for (const JsonValue& pv : props->arr) {
            AuthoredProp pr;
            pr.glb = strOr(pv, "glb");
            pr.pos = vec3Or(pv, "pos", pr.pos);
            pr.rotEuler = vec3Or(pv, "rot", pr.rotEuler);
            pr.scale = vec3Or(pv, "scale", pr.scale);
            pr.collides = boolOr(pv, "collides", true);
            pr.walkable = boolOr(pv, "walkable", false);
            pr.castsShadow = boolOr(pv, "castsShadow", true);
            pr.visible = boolOr(pv, "visible", true);
            pr.variant = uint8_t(floatOr(pv, "variant", 0.0f));
            pr.lod = lodFromName(strOr(pv, "lod"));
            pr.anchor = vec3Or(pv, "anchor", pr.pos);
            if (!pr.glb.empty()) out.props.push_back(std::move(pr));
        }
    }
    const std::string sceneDir = std::filesystem::path(jsonPath).parent_path().string();
    if (const JsonValue* table = root.get("propTable"); table && table->type == JsonValue::Array) {
        const std::string bin = strOr(root, "propsBin");
        if (!bin.empty()) loadPropsBin((std::filesystem::path(sceneDir) / bin).string(), *table, out.props);
    }
    if (const JsonValue* t = root.get("terrain"); t && t->type == JsonValue::Object) {
        out.terrain.palette = strOr(*t, "palette");
        if (const JsonValue* m = t->get("materials"); m && m->type == JsonValue::Array)
            for (const JsonValue& v : m->arr) out.terrain.materials.push_back(v.s);
        if (const JsonValue* m = t->get("tiles"); m && m->type == JsonValue::Array)
            for (const JsonValue& v : m->arr) out.terrain.tiles.push_back(float(v.n));
        if (const JsonValue* ls = t->get("layers"); ls && ls->type == JsonValue::Array)
            for (const JsonValue& lv : ls->arr) {
                AuthoredTerrainLayer l;
                l.png = (std::filesystem::path(sceneDir) / strOr(lv, "png")).string();
                l.x0 = floatOr(lv, "x0", 0.0f);
                l.z0 = floatOr(lv, "z0", 0.0f);
                l.cell = floatOr(lv, "cell", 1.0f);
                l.minY = floatOr(lv, "minY", 0.0f);
                l.step = floatOr(lv, "step", 0.01f);
                out.terrain.layers.push_back(std::move(l));
            }
    }

    if (const JsonValue* lights = root.get("lights"); lights && lights->type == JsonValue::Array) {
        out.lights.reserve(lights->arr.size());
        for (const JsonValue& lv : lights->arr) {
            AuthoredLight al;
            al.pos = vec3Or(lv, "pos", al.pos);
            al.color = vec3Or(lv, "color", al.color);
            al.radius = floatOr(lv, "radius", al.radius);
            al.intensity = floatOr(lv, "intensity", al.intensity);
            out.lights.push_back(al);
        }
    }

    if (const JsonValue* probes = root.get("probes"); probes && probes->type == JsonValue::Array) {
        out.probes.reserve(probes->arr.size());
        for (const JsonValue& rv : probes->arr) {
            AuthoredProbe ap;
            ap.pos = vec3Or(rv, "pos", ap.pos);
            ap.radius = floatOr(rv, "radius", ap.radius);
            ap.tint = vec3Or(rv, "tint", ap.tint);
            out.probes.push_back(ap);
        }
    }

    if (const JsonValue* vents = root.get("steamVents"); vents && vents->type == JsonValue::Array) {
        out.steamVents.reserve(vents->arr.size());
        for (const JsonValue& sv : vents->arr) {
            AuthoredSteamVent av;
            av.pos = vec3Or(sv, "pos", av.pos);
            av.dir = normalize(vec3Or(sv, "dir", av.dir));
            av.radius = floatOr(sv, "radius", av.radius);
            av.color = vec3Or(sv, "color", av.color);
            out.steamVents.push_back(av);
        }
    }

    if (const JsonValue* pois = root.get("pois"); pois && pois->type == JsonValue::Array) {
        out.pois.reserve(pois->arr.size());
        for (const JsonValue& iv : pois->arr) {
            AuthoredPoi ai;
            ai.id = strOr(iv, "id");
            ai.kind = strOr(iv, "kind");
            ai.pos = vec3Or(iv, "pos", ai.pos);
            ai.yaw = floatOr(iv, "yaw", 0.0f);
            ai.targetMap = strOr(iv, "targetMap");
            ai.targetSite = int(floatOr(iv, "targetSite", -1.0f));
            ai.building = int(floatOr(iv, "building", -1.0f));
            out.pois.push_back(std::move(ai));
        }
    }
    parseNavGraph(root, out);
    parseBuildings(root, out);

    return true;
}

}
