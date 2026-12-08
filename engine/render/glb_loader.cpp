#include "engine/render/glb_loader.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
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

std::string lowerStr(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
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
    float asFloat(float def = 0.0f) const { return kind == Num ? float(num) : def; }
    bool asBool(bool def = false) const { return kind == Bool ? (num != 0.0) : def; }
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
    if (t == "MAT4") return 16;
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

Vec3 transformNormal(const Mat4& m, Vec3 n) {
    const float a00 = m(0, 0), a01 = m(0, 1), a02 = m(0, 2);
    const float a10 = m(1, 0), a11 = m(1, 1), a12 = m(1, 2);
    const float a20 = m(2, 0), a21 = m(2, 1), a22 = m(2, 2);
    const float c00 = a11 * a22 - a12 * a21;
    const float c01 = a12 * a20 - a10 * a22;
    const float c02 = a10 * a21 - a11 * a20;
    const float c10 = a02 * a21 - a01 * a22;
    const float c11 = a00 * a22 - a02 * a20;
    const float c12 = a01 * a20 - a00 * a21;
    const float c20 = a01 * a12 - a02 * a11;
    const float c21 = a02 * a10 - a00 * a12;
    const float c22 = a00 * a11 - a01 * a10;
    Vec3 r{c00 * n.x + c01 * n.y + c02 * n.z, c10 * n.x + c11 * n.y + c12 * n.z, c20 * n.x + c21 * n.y + c22 * n.z};
    if (length(r) <= 1e-8f) r = m.transformDir(n);
    return length(r) > 1e-8f ? normalize(r) : Vec3{0.0f, 1.0f, 0.0f};
}

Mat4 nodeLocalMatrix(const JsonVal& node) {
    if (const JsonVal* mat = node.get("matrix"); mat && mat->kind == JsonVal::Arr && mat->arr.size() == 16) {
        Mat4 r;
        for (size_t k = 0; k < 16; ++k) r.m[k] = mat->arr[k].asFloat(k % 5 == 0 ? 1.0f : 0.0f);
        return r;
    }
    Vec3 t{0.0f, 0.0f, 0.0f};
    Quat q{0.0f, 0.0f, 0.0f, 1.0f};
    Vec3 s{1.0f, 1.0f, 1.0f};
    if (const JsonVal* tv = node.get("translation"); tv && tv->kind == JsonVal::Arr && tv->arr.size() >= 3)
        t = {tv->arr[0].asFloat(0.0f), tv->arr[1].asFloat(0.0f), tv->arr[2].asFloat(0.0f)};
    if (const JsonVal* qv = node.get("rotation"); qv && qv->kind == JsonVal::Arr && qv->arr.size() >= 4)
        q = {qv->arr[0].asFloat(0.0f), qv->arr[1].asFloat(0.0f), qv->arr[2].asFloat(0.0f), qv->arr[3].asFloat(1.0f)};
    if (const JsonVal* sv = node.get("scale"); sv && sv->kind == JsonVal::Arr && sv->arr.size() >= 3)
        s = {sv->arr[0].asFloat(1.0f), sv->arr[1].asFloat(1.0f), sv->arr[2].asFloat(1.0f)};
    return Mat4::trs(t, q, s);
}

uint32_t parseBodyRegionName(const std::string& raw) {
    const std::string s = lowerStr(raw);
    if (s.find("scalp") != std::string::npos) return 1u << 0;
    if (s.find("torso") != std::string::npos || s.find("chest") != std::string::npos) return 1u << 1;
    if (s.find("upper_arm") != std::string::npos || s.find("upperarm") != std::string::npos) return 1u << 2;
    if (s.find("forearm") != std::string::npos) return 1u << 3;
    if (s.find("hand") != std::string::npos) return 1u << 4;
    if (s.find("thigh") != std::string::npos) return 1u << 5;
    if (s.find("shin") != std::string::npos || s.find("calf") != std::string::npos) return 1u << 6;
    if (s.find("feet") != std::string::npos || s.find("foot") != std::string::npos) return 1u << 7;
    return 0;
}

int resolveTextureSource(const JsonVal& root, int texIdx) {
    const JsonVal* textures = root.get("textures");
    if (!textures || texIdx < 0) return -1;
    const JsonVal* tex = textures->at(size_t(texIdx));
    if (!tex) return -1;
    const JsonVal* src = tex->get("source");
    return src ? src->asInt(-1) : -1;
}

int readTextureInfoIndex(const JsonVal& root, const JsonVal* parent, const char* key) {
    if (!parent) return -1;
    const JsonVal* info = parent->get(key);
    if (!info) return -1;
    const JsonVal* idx = info->get("index");
    return idx ? resolveTextureSource(root, idx->asInt(-1)) : -1;
}

void parseImages(const JsonVal& root, const uint8_t* binPtr, size_t binLen, const std::string& baseDir, std::vector<GlbImageData>& out) {
    const JsonVal* imgs = root.get("images");
    const JsonVal* views = root.get("bufferViews");
    if (!imgs || imgs->kind != JsonVal::Arr) return;
    out.resize(imgs->arr.size());
    for (size_t i = 0; i < imgs->arr.size(); ++i) {
        const JsonVal& im = imgs->arr[i];
        GlbImageData& dst = out[i];
        if (const JsonVal* mt = im.get("mimeType")) dst.mimeType = mt->asStr();
        if (const JsonVal* uri = im.get("uri")) dst.uri = uri->asStr();
        if (const JsonVal* bvIdx = im.get("bufferView"); bvIdx && views) {
            const JsonVal* bv = views->at(size_t(bvIdx->asInt(-1)));
            if (bv) {
                const size_t off = size_t(std::max(0, bv->get("byteOffset") ? bv->get("byteOffset")->asInt(0) : 0));
                const size_t len = size_t(std::max(0, bv->get("byteLength") ? bv->get("byteLength")->asInt(0) : 0));
                if (off + len <= binLen && len > 0) dst.bytes.assign(binPtr + off, binPtr + off + len);
            }
        } else if (!dst.uri.empty() && !baseDir.empty() && dst.uri.rfind("data:", 0) != 0) {
            const std::filesystem::path p = std::filesystem::path(baseDir) / dst.uri;
            std::ifstream f(p, std::ios::binary | std::ios::ate);
            if (f) {
                const std::streamsize sz = f.tellg();
                if (sz > 0) {
                    f.seekg(0, std::ios::beg);
                    dst.bytes.resize(size_t(sz));
                    f.read(reinterpret_cast<char*>(dst.bytes.data()), sz);
                    dst.uri = p.lexically_normal().generic_string();
                }
            }
        }
    }
}

void parseMaterials(const JsonVal& root, std::vector<GlbMaterial>& out) {
    const JsonVal* mats = root.get("materials");
    if (!mats || mats->kind != JsonVal::Arr) return;
    out.resize(mats->arr.size());
    for (size_t i = 0; i < mats->arr.size(); ++i) {
        const JsonVal& m = mats->arr[i];
        GlbMaterial& gm = out[i];
        if (const JsonVal* nm = m.get("name")) gm.name = nm->asStr();
        if (const JsonVal* pbr = m.get("pbrMetallicRoughness")) {
            if (const JsonVal* bcf = pbr->get("baseColorFactor"); bcf && bcf->kind == JsonVal::Arr && bcf->arr.size() >= 3) {
                gm.baseColor.x = bcf->arr[0].asFloat(1.0f);
                gm.baseColor.y = bcf->arr[1].asFloat(1.0f);
                gm.baseColor.z = bcf->arr[2].asFloat(1.0f);
                gm.baseColor.w = bcf->arr.size() >= 4 ? bcf->arr[3].asFloat(1.0f) : 1.0f;
            }
            gm.baseColorTex = readTextureInfoIndex(root, pbr, "baseColorTexture");
            gm.ormTex = readTextureInfoIndex(root, pbr, "metallicRoughnessTexture");
            if (const JsonVal* mf = pbr->get("metallicFactor")) gm.metallic = mf->asFloat(1.0f);
            else if (gm.ormTex >= 0) gm.metallic = 1.0f;
            if (const JsonVal* rf = pbr->get("roughnessFactor")) gm.roughness = rf->asFloat(1.0f);
        }
        if (const JsonVal* nt = m.get("normalTexture")) {
            gm.normalTex = readTextureInfoIndex(root, &m, "normalTexture");
            if (const JsonVal* sc = nt->get("scale")) gm.normalScale = sc->asFloat(1.0f);
        }
        if (const JsonVal* ot = m.get("occlusionTexture")) {
            const int occImg = readTextureInfoIndex(root, &m, "occlusionTexture");
            if (gm.ormTex < 0) gm.ormTex = occImg;
            if (const JsonVal* st = ot->get("strength")) gm.occlusionStrength = st->asFloat(1.0f);
        }
        gm.emissiveTex = readTextureInfoIndex(root, &m, "emissiveTexture");
        if (const JsonVal* ef = m.get("emissiveFactor"); ef && ef->kind == JsonVal::Arr && ef->arr.size() >= 3)
            gm.emissiveFactor = {ef->arr[0].asFloat(0.0f), ef->arr[1].asFloat(0.0f), ef->arr[2].asFloat(0.0f)};
        if (const JsonVal* am = m.get("alphaMode")) {
            const std::string mode = am->asStr();
            if (mode == "MASK") gm.alphaMode = GlbAlphaMode::Mask;
            else if (mode == "BLEND") gm.alphaMode = GlbAlphaMode::Blend;
        }
        if (const JsonVal* ac = m.get("alphaCutoff")) gm.alphaCutoff = ac->asFloat(0.5f);
        if (const JsonVal* ds = m.get("doubleSided")) gm.doubleSided = ds->asBool(false);
        if (const JsonVal* ex = m.get("extras"); ex && ex->kind == JsonVal::Obj) {
            if (const JsonVal* sm = ex->get("shadingModel")) {
                const std::string s = lowerStr(sm->asStr());
                if (s == "skin") gm.shadingModel = GlbShadingModel::Skin;
                else if (s == "hair") gm.shadingModel = GlbShadingModel::Hair;
                else if (s == "water") gm.shadingModel = GlbShadingModel::Water;
                else if (s == "waterfall") gm.shadingModel = GlbShadingModel::Waterfall;
                else if (s == "lava" || s == "molten") gm.shadingModel = GlbShadingModel::Lava;
            }
            if (const JsonVal* hb = ex->get("hideBodyMask")) {
                if (hb->kind == JsonVal::Num) {
                    gm.hideBodyMask = uint32_t(std::max(0, hb->asInt(0)));
                } else if (hb->kind == JsonVal::Arr) {
                    for (const JsonVal& r : hb->arr) gm.hideBodyMask |= parseBodyRegionName(r.asStr());
                }
            }
            if (const JsonVal* dt = ex->get("dyeMaskTexture")) {
                if (dt->kind == JsonVal::Num) gm.dyeMaskTex = resolveTextureSource(root, dt->asInt(-1));
                else if (dt->kind == JsonVal::Obj && dt->get("index"))
                    gm.dyeMaskTex = resolveTextureSource(root, dt->get("index")->asInt(-1));
            }
        }
        const std::string nmLower = lowerStr(gm.name);
        if (gm.shadingModel == GlbShadingModel::Standard) {
            if (nmLower.find("skin") != std::string::npos || nmLower.find("face") != std::string::npos || nmLower.find("body") != std::string::npos)
                gm.shadingModel = GlbShadingModel::Skin;
            else if (nmLower.find("hair") != std::string::npos || nmLower.find("beard") != std::string::npos)
                gm.shadingModel = GlbShadingModel::Hair;
            else if (nmLower.find("waterfall") != std::string::npos)
                gm.shadingModel = GlbShadingModel::Waterfall;
            else if (nmLower == "water" || nmLower.find("harbor_water") != std::string::npos)
                gm.shadingModel = GlbShadingModel::Water;
            else if (nmLower == "lava" || nmLower == "molten" || nmLower.find("lava_") != std::string::npos)
                gm.shadingModel = GlbShadingModel::Lava;
        }
    }
}

void parseSkins(const JsonVal& root, const uint8_t* binPtr, size_t binLen, std::vector<GlbSkin>& out) {
    const JsonVal* skins = root.get("skins");
    const JsonVal* nodes = root.get("nodes");
    if (!skins || skins->kind != JsonVal::Arr || !nodes || nodes->kind != JsonVal::Arr) return;
    out.resize(skins->arr.size());
    for (size_t si = 0; si < skins->arr.size(); ++si) {
        const JsonVal& sk = skins->arr[si];
        GlbSkin& gs = out[si];
        if (const JsonVal* joints = sk.get("joints"); joints && joints->kind == JsonVal::Arr) {
            gs.jointNames.reserve(joints->arr.size());
            for (const JsonVal& jv : joints->arr) {
                const JsonVal* nd = nodes->at(size_t(jv.asInt(-1)));
                const JsonVal* nm = nd ? nd->get("name") : nullptr;
                gs.jointNames.push_back(nm ? nm->asStr() : std::string());
            }
        }
        if (const JsonVal* ibmVal = sk.get("inverseBindMatrices")) {
            AccessorRef acc{};
            if (resolveAccessor(root, ibmVal->asInt(-1), binPtr, binLen, acc) && acc.componentType == 5126 && acc.type == "MAT4") {
                gs.inverseBindMatrices.resize(acc.count);
                for (size_t i = 0; i < acc.count; ++i) {
                    const uint8_t* p = acc.base + i * acc.stride;
                    for (int k = 0; k < 16; ++k) gs.inverseBindMatrices[i].m[k] = readF32(p + size_t(k) * 4);
                }
            }
        }
    }
}

Vec4 readColorAttr(const AccessorRef& acc, size_t idx) {
    const uint8_t* p = acc.base + idx * acc.stride;
    const int nComp = typeComps(acc.type);
    float c[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    for (int k = 0; k < nComp && k < 4; ++k) {
        if (acc.componentType == 5126) c[k] = readF32(p + size_t(k) * 4);
        else if (acc.componentType == 5121) c[k] = float(p[k]) / 255.0f;
        else if (acc.componentType == 5123) c[k] = float(readU16(p + size_t(k) * 2)) / 65535.0f;
    }
    return {std::clamp(c[0], 0.0f, 1.0f), std::clamp(c[1], 0.0f, 1.0f), std::clamp(c[2], 0.0f, 1.0f), std::clamp(c[3], 0.0f, 1.0f)};
}

uint8_t floatToByte(float v) { return uint8_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); }

bool parsePrimitive(const JsonVal& root, const JsonVal& prim, const uint8_t* binPtr, size_t binLen, const Mat4& worldXf,
                    const std::vector<GlbMaterial>& materials, const std::string& nodeName, int skinIndex, uint32_t nodeBodyRegion,
                    GlbPrimitive& dst, std::string* err) {
    const JsonVal* attrs = prim.get("attributes");
    const JsonVal* posId = attrs ? attrs->get("POSITION") : nullptr;
    if (!posId) return fail(err, "POSITION-Attribut fehlt");

    AccessorRef posAcc{};
    if (!resolveAccessor(root, posId->asInt(-1), binPtr, binLen, posAcc) || posAcc.componentType != 5126 || posAcc.type != "VEC3")
        return fail(err, "Ungueltiger POSITION-Accessor");

    AccessorRef normAcc{}, tanAcc{}, uvAcc{}, colAcc{}, jointAcc{}, weightAcc{};
    const bool hasNorm = attrs->get("NORMAL") &&
                         resolveAccessor(root, attrs->get("NORMAL")->asInt(-1), binPtr, binLen, normAcc) &&
                         normAcc.componentType == 5126 && normAcc.type == "VEC3" && normAcc.count == posAcc.count;
    const bool hasTan = attrs->get("TANGENT") &&
                        resolveAccessor(root, attrs->get("TANGENT")->asInt(-1), binPtr, binLen, tanAcc) &&
                        tanAcc.componentType == 5126 && tanAcc.type == "VEC4" && tanAcc.count == posAcc.count;
    const bool hasUv = attrs->get("TEXCOORD_0") &&
                       resolveAccessor(root, attrs->get("TEXCOORD_0")->asInt(-1), binPtr, binLen, uvAcc) &&
                       uvAcc.componentType == 5126 && uvAcc.type == "VEC2" && uvAcc.count == posAcc.count;
    const bool hasColor = attrs->get("COLOR_0") &&
                          resolveAccessor(root, attrs->get("COLOR_0")->asInt(-1), binPtr, binLen, colAcc) &&
                          (colAcc.componentType == 5126 || colAcc.componentType == 5121 || colAcc.componentType == 5123) &&
                          (colAcc.type == "VEC3" || colAcc.type == "VEC4") && colAcc.count == posAcc.count;
    const bool hasJoints = attrs->get("JOINTS_0") &&
                           resolveAccessor(root, attrs->get("JOINTS_0")->asInt(-1), binPtr, binLen, jointAcc) &&
                           (jointAcc.componentType == 5121 || jointAcc.componentType == 5123) &&
                           jointAcc.type == "VEC4" && jointAcc.count == posAcc.count;
    const bool hasWeights = attrs->get("WEIGHTS_0") &&
                            resolveAccessor(root, attrs->get("WEIGHTS_0")->asInt(-1), binPtr, binLen, weightAcc) &&
                            weightAcc.componentType == 5126 && weightAcc.type == "VEC4" && weightAcc.count == posAcc.count;

    const int matIdx = prim.get("material") ? prim.get("material")->asInt(-1) : -1;
    dst.materialIndex = matIdx;
    dst.skinIndex = skinIndex;
    dst.nodeName = nodeName;
    if (matIdx >= 0 && size_t(matIdx) < materials.size()) {
        dst.materialName = materials[size_t(matIdx)].name;
        dst.baseColor = materials[size_t(matIdx)].baseColor;
    } else {
        dst.materialName.clear();
        dst.baseColor = {1.0f, 1.0f, 1.0f, 1.0f};
    }
    dst.bodyRegionBit = nodeBodyRegion != 0 ? nodeBodyRegion : parseBodyRegionName(dst.materialName);

    dst.mesh.vertices.reserve(posAcc.count);
    for (size_t i = 0; i < posAcc.count; ++i) {
        const uint8_t* pp = posAcc.base + i * posAcc.stride;
        const Vec3 p = worldXf.transformPoint({readF32(pp), readF32(pp + 4), readF32(pp + 8)});
        Vec3 n{0.0f, 1.0f, 0.0f};
        if (hasNorm) {
            const uint8_t* np = normAcc.base + i * normAcc.stride;
            const Vec3 rawN{readF32(np), readF32(np + 4), readF32(np + 8)};
            if (length(rawN) > 1e-6f) n = transformNormal(worldXf, normalize(rawN));
        }
        float u = 0.0f, v = 0.0f;
        if (hasUv) {
            const uint8_t* up = uvAcc.base + i * uvAcc.stride;
            u = readF32(up);
            v = readF32(up + 4);
        }
        dst.mesh.vertex(p, n, u, v);
        MeshVertex& mv = dst.mesh.vertices.back();
        if (hasTan) {
            const uint8_t* tp = tanAcc.base + i * tanAcc.stride;
            const Vec3 rawT{readF32(tp), readF32(tp + 4), readF32(tp + 8)};
            const float sign = readF32(tp + 12) < 0.0f ? -1.0f : 1.0f;
            const Vec3 wt = worldXf.transformDir(rawT);
            const float tl = length(wt);
            mv.tangent = packTangent(tl > 1e-6f ? (wt / tl) : Vec3{1.0f, 0.0f, 0.0f}, sign);
        }
        Vec4 col = dst.baseColor;
        if (hasColor) {
            const Vec4 vc = readColorAttr(colAcc, i);
            col = {col.x * vc.x, col.y * vc.y, col.z * vc.z, col.w * vc.w};
        }
        mv.r = floatToByte(col.x);
        mv.g = floatToByte(col.y);
        mv.b = floatToByte(col.z);
        mv.a = floatToByte(col.w);
    }

    if (hasJoints && hasWeights) {
        dst.mesh.skin.resize(posAcc.count);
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
                dst.mesh.skin[i].bone[k] = jb[k];
                const int wq = sum > 1e-6f ? int(std::lround(wf[k] / sum * 255.0f)) : (k == 0 ? 255 : 0);
                dst.mesh.skin[i].weight[k] = uint8_t(std::clamp(wq, 0, 255));
                total += dst.mesh.skin[i].weight[k];
            }
            const int fix = std::clamp(int(dst.mesh.skin[i].weight[0]) + (255 - total), 0, 255);
            dst.mesh.skin[i].weight[0] = uint8_t(fix);
        }
    }

    if (const JsonVal* idxVal = prim.get("indices")) {
        AccessorRef idxAcc{};
        if (!resolveAccessor(root, idxVal->asInt(-1), binPtr, binLen, idxAcc) ||
            (idxAcc.componentType != 5123 && idxAcc.componentType != 5125) || idxAcc.type != "SCALAR")
            return fail(err, "Ungueltiger Index-Accessor");
        dst.mesh.indices.reserve(idxAcc.count);
        for (size_t i = 0; i < idxAcc.count; ++i) {
            const uint8_t* ip = idxAcc.base + i * idxAcc.stride;
            const uint32_t v = idxAcc.componentType == 5123 ? readU16(ip) : readU32(ip);
            if (v >= dst.mesh.vertices.size()) return fail(err, "Vertex-Index ausserhalb des Bereichs");
            dst.mesh.indices.push_back(v);
        }
    } else {
        dst.mesh.indices.reserve(dst.mesh.vertices.size());
        for (uint32_t i = 0; i < uint32_t(dst.mesh.vertices.size()); ++i) dst.mesh.indices.push_back(i);
    }
    if (!hasNorm && !dst.mesh.indices.empty()) dst.mesh.computeNormals();
    if (!hasTan && !dst.mesh.indices.empty()) dst.mesh.computeTangents();
    return !dst.mesh.indices.empty();
}

struct NodeMeshInstance {
    int meshIdx = -1;
    int skinIdx = -1;
    Mat4 worldXf;
    std::string nodeName;
    uint32_t bodyRegion = 0;
};

void collectNodeMeshes(const JsonVal& root, int nodeIdx, const Mat4& parentXf, std::vector<NodeMeshInstance>& out, std::vector<uint8_t>& visited) {
    const JsonVal* nodes = root.get("nodes");
    if (!nodes || nodeIdx < 0 || size_t(nodeIdx) >= nodes->arr.size() || visited[size_t(nodeIdx)]) return;
    visited[size_t(nodeIdx)] = 1;
    const JsonVal& node = nodes->arr[size_t(nodeIdx)];
    const int skinIdx = node.get("skin") ? node.get("skin")->asInt(-1) : -1;
    const Mat4 worldXf = skinIdx >= 0 ? Mat4{} : (parentXf * nodeLocalMatrix(node));
    const std::string nName = node.get("name") ? node.get("name")->asStr() : std::string();
    uint32_t bodyReg = parseBodyRegionName(nName);
    if (const JsonVal* ex = node.get("extras"); ex && ex->kind == JsonVal::Obj) {
        if (const JsonVal* br = ex->get("bodyRegion")) bodyReg |= parseBodyRegionName(br->asStr());
    }
    if (const JsonVal* meshIdx = node.get("mesh"); meshIdx && meshIdx->asInt(-1) >= 0)
        out.push_back({meshIdx->asInt(-1), skinIdx, worldXf, nName, bodyReg});
    if (const JsonVal* children = node.get("children"); children && children->kind == JsonVal::Arr) {
        for (const JsonVal& ch : children->arr) collectNodeMeshes(root, ch.asInt(-1), worldXf, out, visited);
    }
}

}  // namespace

bool parseGlbAsset(const uint8_t* data, size_t size, GlbAsset& out, const std::string& baseDir, std::string* err) {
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
    if (!meshes || meshes->kind != JsonVal::Arr || meshes->arr.empty()) return fail(err, "Keine Meshes im GLB");

    parseImages(root, binPtr, binLen, baseDir, out.images);
    parseMaterials(root, out.materials);
    parseSkins(root, binPtr, binLen, out.skins);

    std::vector<NodeMeshInstance> instances;
    const JsonVal* nodes = root.get("nodes");
    if (nodes && nodes->kind == JsonVal::Arr && !nodes->arr.empty()) {
        std::vector<uint8_t> visited(nodes->arr.size(), 0);
        const JsonVal* scenes = root.get("scenes");
        const int defScene = root.get("scene") ? root.get("scene")->asInt(0) : 0;
        const JsonVal* sc = (scenes && defScene >= 0) ? scenes->at(size_t(defScene)) : nullptr;
        const JsonVal* scNodes = sc ? sc->get("nodes") : nullptr;
        if (scNodes && scNodes->kind == JsonVal::Arr && !scNodes->arr.empty()) {
            for (const JsonVal& n : scNodes->arr) collectNodeMeshes(root, n.asInt(-1), Mat4{}, instances, visited);
        } else {
            std::vector<uint8_t> hasParent(nodes->arr.size(), 0);
            for (const JsonVal& nd : nodes->arr)
                if (const JsonVal* ch = nd.get("children"); ch && ch->kind == JsonVal::Arr)
                    for (const JsonVal& c : ch->arr)
                        if (const int ci = c.asInt(-1); ci >= 0 && size_t(ci) < hasParent.size()) hasParent[size_t(ci)] = 1;
            for (size_t ni = 0; ni < nodes->arr.size(); ++ni)
                if (!hasParent[ni]) collectNodeMeshes(root, int(ni), Mat4{}, instances, visited);
        }
    }
    if (instances.empty()) {
        for (size_t mi = 0; mi < meshes->arr.size(); ++mi) instances.push_back({int(mi), -1, Mat4{}, std::string(), 0});
    }

    for (const NodeMeshInstance& inst : instances) {
        const JsonVal* mesh = meshes->at(size_t(inst.meshIdx));
        const JsonVal* prims = mesh ? mesh->get("primitives") : nullptr;
        if (!prims || prims->kind != JsonVal::Arr) continue;
        for (const JsonVal& prim : prims->arr) {
            GlbPrimitive gp;
            if (!parsePrimitive(root, prim, binPtr, binLen, inst.worldXf, out.materials, inst.nodeName, inst.skinIdx, inst.bodyRegion, gp, err))
                return false;
            out.primitives.push_back(std::move(gp));
        }
    }
    return !out.primitives.empty() || fail(err, "Keine gueltigen Primitives im GLB");
}

bool loadGlbAsset(const std::string& path, GlbAsset& out, std::string* err) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return fail(err, "Datei nicht lesbar");
    const std::streamsize sz = in.tellg();
    if (sz <= 0) return fail(err, "Leere GLB-Datei");
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    if (!in.read(reinterpret_cast<char*>(buf.data()), sz)) return fail(err, "Lesefehler");
    const std::string baseDir = std::filesystem::path(path).parent_path().string();
    return parseGlbAsset(buf.data(), buf.size(), out, baseDir, err);
}

bool parseGlbPrimitives(const uint8_t* data, size_t size, std::vector<GlbPrimitive>& out, std::string* err) {
    GlbAsset asset;
    if (!parseGlbAsset(data, size, asset, {}, err)) return false;
    out = std::move(asset.primitives);
    return !out.empty();
}

bool loadGlbPrimitives(const std::string& path, std::vector<GlbPrimitive>& out, std::string* err) {
    GlbAsset asset;
    if (!loadGlbAsset(path, asset, err)) return false;
    out = std::move(asset.primitives);
    return !out.empty();
}

bool parseGlb(const uint8_t* data, size_t size, MeshData& out, std::string* err) {
    out = {};
    std::vector<GlbPrimitive> prims;
    if (!parseGlbPrimitives(data, size, prims, err)) return false;
    for (GlbPrimitive& gp : prims) {
        const uint32_t base = uint32_t(out.vertices.size());
        const bool hadSkin = !out.skin.empty();
        out.vertices.insert(out.vertices.end(), gp.mesh.vertices.begin(), gp.mesh.vertices.end());
        if (!gp.mesh.skin.empty()) {
            if (!hadSkin && base > 0) out.skin.resize(base);
            out.skin.insert(out.skin.end(), gp.mesh.skin.begin(), gp.mesh.skin.end());
        } else if (hadSkin) {
            out.skin.resize(out.vertices.size());
        }
        for (uint32_t idx : gp.mesh.indices) out.indices.push_back(base + idx);
    }
    return !out.indices.empty();
}

bool loadGlbFile(const std::string& path, MeshData& out, std::string* err) {
    GlbAsset asset;
    if (!loadGlbAsset(path, asset, err)) return false;
    out = {};
    for (GlbPrimitive& gp : asset.primitives) {
        const uint32_t base = uint32_t(out.vertices.size());
        const bool hadSkin = !out.skin.empty();
        out.vertices.insert(out.vertices.end(), gp.mesh.vertices.begin(), gp.mesh.vertices.end());
        if (!gp.mesh.skin.empty()) {
            if (!hadSkin && base > 0) out.skin.resize(base);
            out.skin.insert(out.skin.end(), gp.mesh.skin.begin(), gp.mesh.skin.end());
        } else if (hadSkin) {
            out.skin.resize(out.vertices.size());
        }
        for (uint32_t idx : gp.mesh.indices) out.indices.push_back(base + idx);
    }
    return !out.indices.empty();
}

}  // namespace mm
