#include "engine/render/glb_loader.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <vector>

namespace mm {
namespace {

uint32_t readU32(const uint8_t* p) {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

uint16_t readU16(const uint8_t* p) {
    uint16_t v = 0;
    std::memcpy(&v, p, 2);
    return v;
}

float readF32(const uint8_t* p) {
    float v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

struct JsonVal {
    enum Kind { Null, Bool, Num, Str, Arr, Obj };
    Kind kind = Null;
    double num = 0;
    std::string str;
    std::vector<JsonVal> arr;
    std::map<std::string, JsonVal> obj;

    const JsonVal* get(const std::string& k) const {
        if (kind != Obj) return nullptr;
        auto it = obj.find(k);
        return it == obj.end() ? nullptr : &it->second;
    }
    const JsonVal* at(size_t i) const { return (kind == Arr && i < arr.size()) ? &arr[i] : nullptr; }
    int asInt(int def = 0) const { return kind == Num ? int(std::lround(num)) : def; }
    std::string asStr() const { return kind == Str ? str : std::string(); }
};

struct JsonParser {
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
    bool parseVal(JsonVal& out) {
        ws();
        if (i >= n) return false;
        const char ch = s[i];
        if (ch == '"') {
            out.kind = JsonVal::Str;
            return parseStr(out.str);
        }
        if (ch == '{') {
            out.kind = JsonVal::Obj;
            ++i;
            if (eat('}')) return true;
            while (true) {
                std::string key;
                if (!parseStr(key) || !eat(':')) return false;
                JsonVal val;
                if (!parseVal(val)) return false;
                out.obj.emplace(std::move(key), std::move(val));
                if (eat('}')) return true;
                if (!eat(',')) return false;
            }
        }
        if (ch == '[') {
            out.kind = JsonVal::Arr;
            ++i;
            if (eat(']')) return true;
            while (true) {
                JsonVal item;
                if (!parseVal(item)) return false;
                out.arr.push_back(std::move(item));
                if (eat(']')) return true;
                if (!eat(',')) return false;
            }
        }
        if (ch == 't' && i + 4 <= n && std::memcmp(s + i, "true", 4) == 0) {
            i += 4;
            out.kind = JsonVal::Bool;
            out.num = 1;
            return true;
        }
        if (ch == 'f' && i + 5 <= n && std::memcmp(s + i, "false", 5) == 0) {
            i += 5;
            out.kind = JsonVal::Bool;
            out.num = 0;
            return true;
        }
        if (ch == 'n' && i + 4 <= n && std::memcmp(s + i, "null", 4) == 0) {
            i += 4;
            out.kind = JsonVal::Null;
            return true;
        }
        if (ch == '-' || std::isdigit(static_cast<unsigned char>(ch))) {
            char* endPtr = nullptr;
            out.num = std::strtod(s + i, &endPtr);
            if (endPtr == s + i) return false;
            i = size_t(endPtr - s);
            out.kind = JsonVal::Num;
            return true;
        }
        return false;
    }
};

struct AccessorRef {
    const uint8_t* base = nullptr;
    size_t count = 0;
    size_t stride = 0;
    int componentType = 0;
    std::string type;
};

int typeComps(const std::string& t) {
    if (t == "SCALAR") return 1;
    if (t == "VEC2") return 2;
    if (t == "VEC3") return 3;
    if (t == "VEC4") return 4;
    return 0;
}

size_t compBytes(int ct) {
    if (ct == 5120 || ct == 5121) return 1;
    if (ct == 5122 || ct == 5123) return 2;
    if (ct == 5125 || ct == 5126) return 4;
    return 0;
}

bool resolveAccessor(const JsonVal& root, int idx, const uint8_t* bin, size_t binSize, AccessorRef& out) {
    const JsonVal* accs = root.get("accessors");
    const JsonVal* views = root.get("bufferViews");
    if (!accs || !views || idx < 0) return false;
    const JsonVal* acc = accs->at(size_t(idx));
    if (!acc) return false;
    const JsonVal* bvIdx = acc->get("bufferView");
    const JsonVal* cnt = acc->get("count");
    const JsonVal* ct = acc->get("componentType");
    const JsonVal* tp = acc->get("type");
    if (!bvIdx || !cnt || !ct || !tp) return false;
    const JsonVal* bv = views->at(size_t(bvIdx->asInt(-1)));
    if (!bv) return false;
    const size_t bvOff = size_t(std::max(0, bv->get("byteOffset") ? bv->get("byteOffset")->asInt(0) : 0));
    const size_t accOff = size_t(std::max(0, acc->get("byteOffset") ? acc->get("byteOffset")->asInt(0) : 0));
    out.count = size_t(std::max(0, cnt->asInt(0)));
    out.componentType = ct->asInt(0);
    out.type = tp->asStr();
    const int nComp = typeComps(out.type);
    const size_t cSize = compBytes(out.componentType);
    if (nComp <= 0 || cSize == 0 || out.count == 0) return false;
    const size_t elemSize = size_t(nComp) * cSize;
    const size_t rawStride = size_t(bv->get("byteStride") ? bv->get("byteStride")->asInt(0) : 0);
    out.stride = rawStride >= elemSize ? rawStride : elemSize;
    const size_t totalOff = bvOff + accOff;
    if (totalOff > binSize || out.count == 0) return false;
    const size_t needed = (out.count - 1) * out.stride + elemSize;
    if (totalOff + needed > binSize) return false;
    out.base = bin + totalOff;
    return true;
}

bool fail(std::string* err, const char* msg) {
    if (err) *err = msg;
    return false;
}

}

bool parseGlb(const uint8_t* data, size_t size, MeshData& out, std::string* err) {
    out = {};
    if (!data || size < 12) return fail(err, "GLB zu kurz");
    if (readU32(data) != 0x46546C67u) return fail(err, "Ungueltige GLB-Signatur");
    if (readU32(data + 4) != 2u) return fail(err, "Nur GLB Version 2 unterstuetzt");
    const uint32_t totalLen = readU32(data + 8);
    if (totalLen > size || totalLen < 12) return fail(err, "Ungueltige GLB-Gesamtlaenge");

    const uint8_t* jsonPtr = nullptr;
    size_t jsonLen = 0;
    const uint8_t* binPtr = nullptr;
    size_t binLen = 0;
    size_t off = 12;
    while (off + 8 <= totalLen) {
        const uint32_t cLen = readU32(data + off);
        const uint32_t cType = readU32(data + off + 4);
        off += 8;
        if (off + cLen > totalLen) return fail(err, "Abgeschnittener GLB-Chunk");
        if (cType == 0x4E4F534Au && !jsonPtr) {
            jsonPtr = data + off;
            jsonLen = cLen;
        } else if (cType == 0x004E4942u && !binPtr) {
            binPtr = data + off;
            binLen = cLen;
        }
        off += cLen;
    }
    if (!jsonPtr || !binPtr) return fail(err, "JSON- oder BIN-Chunk fehlt");

    JsonParser jp{reinterpret_cast<const char*>(jsonPtr), jsonLen, 0};
    JsonVal root;
    if (!jp.parseVal(root)) return fail(err, "GLB-JSON ungueltig");

    const JsonVal* meshes = root.get("meshes");
    const JsonVal* m0 = meshes ? meshes->at(0) : nullptr;
    const JsonVal* prims = m0 ? m0->get("primitives") : nullptr;
    const JsonVal* prim = prims ? prims->at(0) : nullptr;
    const JsonVal* attrs = prim ? prim->get("attributes") : nullptr;
    const JsonVal* posId = attrs ? attrs->get("POSITION") : nullptr;
    if (!posId) return fail(err, "POSITION-Attribut fehlt");

    AccessorRef posAcc{};
    if (!resolveAccessor(root, posId->asInt(-1), binPtr, binLen, posAcc) || posAcc.componentType != 5126 || posAcc.type != "VEC3")
        return fail(err, "Ungueltiger POSITION-Accessor");

    AccessorRef normAcc{}, uvAcc{}, jointAcc{}, weightAcc{};
    const bool hasNorm = attrs->get("NORMAL") &&
                         resolveAccessor(root, attrs->get("NORMAL")->asInt(-1), binPtr, binLen, normAcc) &&
                         normAcc.componentType == 5126 && normAcc.type == "VEC3" && normAcc.count == posAcc.count;
    const bool hasUv = attrs->get("TEXCOORD_0") &&
                       resolveAccessor(root, attrs->get("TEXCOORD_0")->asInt(-1), binPtr, binLen, uvAcc) &&
                       uvAcc.componentType == 5126 && uvAcc.type == "VEC2" && uvAcc.count == posAcc.count;
    const bool hasJoints = attrs->get("JOINTS_0") &&
                           resolveAccessor(root, attrs->get("JOINTS_0")->asInt(-1), binPtr, binLen, jointAcc) &&
                           (jointAcc.componentType == 5121 || jointAcc.componentType == 5123) &&
                           jointAcc.type == "VEC4" && jointAcc.count == posAcc.count;
    const bool hasWeights = attrs->get("WEIGHTS_0") &&
                            resolveAccessor(root, attrs->get("WEIGHTS_0")->asInt(-1), binPtr, binLen, weightAcc) &&
                            weightAcc.componentType == 5126 && weightAcc.type == "VEC4" && weightAcc.count == posAcc.count;

    out.vertices.reserve(posAcc.count);
    for (size_t i = 0; i < posAcc.count; ++i) {
        const uint8_t* pp = posAcc.base + i * posAcc.stride;
        const Vec3 p{readF32(pp), readF32(pp + 4), readF32(pp + 8)};
        Vec3 n{0, 1, 0};
        if (hasNorm) {
            const uint8_t* np = normAcc.base + i * normAcc.stride;
            const Vec3 rawN{readF32(np), readF32(np + 4), readF32(np + 8)};
            if (length(rawN) > 1e-6f) n = normalize(rawN);
        }
        float u = 0, v = 0;
        if (hasUv) {
            const uint8_t* up = uvAcc.base + i * uvAcc.stride;
            u = readF32(up);
            v = readF32(up + 4);
        }
        out.vertex(p, n, u, v);
        out.vertices.back().r = out.vertices.back().g = out.vertices.back().b = out.vertices.back().a = 255;
    }

    if (hasJoints && hasWeights) {
        out.skin.resize(posAcc.count);
        for (size_t i = 0; i < posAcc.count; ++i) {
            const uint8_t* jpPtr = jointAcc.base + i * jointAcc.stride;
            const uint8_t* wpPtr = weightAcc.base + i * weightAcc.stride;
            float wf[4]{};
            uint8_t jb[4]{};
            for (int k = 0; k < 4; ++k) {
                const uint32_t ji = jointAcc.componentType == 5121 ? jpPtr[k] : readU16(jpPtr + size_t(k) * 2);
                jb[k] = uint8_t(std::min<uint32_t>(ji, 255u));
                wf[k] = std::max(0.0f, readF32(wpPtr + size_t(k) * 4));
            }
            const float sum = wf[0] + wf[1] + wf[2] + wf[3];
            int total = 0;
            for (int k = 0; k < 4; ++k) {
                out.skin[i].bone[k] = jb[k];
                const int wq = sum > 1e-6f ? int(std::lround(wf[k] / sum * 255.0f)) : (k == 0 ? 255 : 0);
                out.skin[i].weight[k] = uint8_t(std::clamp(wq, 0, 255));
                total += out.skin[i].weight[k];
            }
            const int fix = std::clamp(int(out.skin[i].weight[0]) + (255 - total), 0, 255);
            out.skin[i].weight[0] = uint8_t(fix);
        }
    }

    if (const JsonVal* idxVal = prim->get("indices")) {
        AccessorRef idxAcc{};
        if (!resolveAccessor(root, idxVal->asInt(-1), binPtr, binLen, idxAcc) ||
            (idxAcc.componentType != 5123 && idxAcc.componentType != 5125) || idxAcc.type != "SCALAR")
            return fail(err, "Ungueltiger Index-Accessor");
        out.indices.reserve(idxAcc.count);
        for (size_t i = 0; i < idxAcc.count; ++i) {
            const uint8_t* ip = idxAcc.base + i * idxAcc.stride;
            const uint32_t v = idxAcc.componentType == 5123 ? readU16(ip) : readU32(ip);
            if (v >= out.vertices.size()) return fail(err, "Vertex-Index ausserhalb des Bereichs");
            out.indices.push_back(v);
        }
    } else {
        out.indices.reserve(out.vertices.size());
        for (uint32_t i = 0; i < uint32_t(out.vertices.size()); ++i) out.indices.push_back(i);
    }
    if (!hasNorm && !out.indices.empty()) out.computeNormals();
    return !out.indices.empty();
}

bool loadGlbFile(const std::string& path, MeshData& out, std::string* err) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return fail(err, "Datei nicht lesbar");
    const std::streamsize sz = in.tellg();
    if (sz <= 0) return fail(err, "Leere GLB-Datei");
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf;
    buf.resize(static_cast<size_t>(sz));
    if (!in.read(reinterpret_cast<char*>(buf.data()), sz)) return fail(err, "Lesefehler");
    return parseGlb(buf.data(), buf.size(), out, err);
}

}
