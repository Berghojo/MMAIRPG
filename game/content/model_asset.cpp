#include "game/content/model_asset.hpp"

#include <cmath>
#include <cstdlib>
#include <map>
#include <mutex>

#include "engine/core/bytes.hpp"
#include "game/content/appearance.hpp"

namespace game {

namespace {

constexpr uint32_t PLAIN_VERSION = 1, TEXTURED_VERSION = 2;
constexpr uint32_t MAX_LODS = 16;
constexpr uint32_t MAX_PARTS = 256;
constexpr uint32_t MAX_VERTICES = 1u << 20;
constexpr uint32_t MAX_VENTS = 64;
constexpr uint8_t LAST_MOTION = 3;

mm::Vec3 readVec3(mm::ByteReader& r) {
    const float x = r.get<float>(), y = r.get<float>(), z = r.get<float>();
    return {x, y, z};
}

bool validSlot(int slot) { return slot < SLOT_COUNT || (slot >= ROLE_PRIMARY && slot <= ROLE_STRAP); }

bool finite(mm::Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

bool readTexturePoints(mm::ByteReader& r, mm::hs::Soup& soup) {
    const uint32_t count = r.get<uint32_t>();
    if (!r.good() || (count != 0 && count != soup.p.size()) || r.left() < size_t(count) * sizeof(float) * 2) return false;
    soup.uv.resize(count);
    for (mm::Vec2& uv : soup.uv) {
        uv.x = r.get<float>();
        uv.y = r.get<float>();
        if (!std::isfinite(uv.x) || !std::isfinite(uv.y)) return false;
    }
    return true;
}

bool readSoup(mm::ByteReader& r, bool textured, mm::hs::Soup& soup) {
    const uint32_t vertices = r.get<uint32_t>();
    if (!r.good() || vertices > MAX_VERTICES || r.left() < size_t(vertices) * sizeof(float) * 3) return false;
    soup.p.resize(vertices);
    for (mm::Vec3& p : soup.p) p = readVec3(r);
    if (!r.array(soup.idx, MAX_VERTICES * 3)) return false;
    if (soup.idx.size() % 3 != 0) return false;
    for (uint32_t i : soup.idx)
        if (i >= soup.p.size()) return false;
    for (const mm::Vec3& p : soup.p)
        if (!finite(p)) return false;
    return !textured || readTexturePoints(r, soup);
}

bool readPart(mm::ByteReader& r, bool textured, uint32_t lods, ModelAssetPart& part) {
    part.slot = r.get<uint8_t>();
    part.motion = r.get<uint8_t>();
    part.pivot = readVec3(r);
    part.axis = readVec3(r);
    part.amount = r.get<float>();
    if (!r.good() || !validSlot(part.slot) || part.motion > LAST_MOTION || !finite(part.pivot) || !finite(part.axis)) return false;
    part.lods.resize(lods);
    for (mm::hs::Soup& soup : part.lods)
        if (!readSoup(r, textured, soup)) return false;
    return true;
}

bool readVents(mm::ByteReader& r, std::vector<ModelAssetVent>& vents) {
    const uint32_t count = r.get<uint32_t>();
    if (!r.good() || count > MAX_VENTS) return false;
    vents.resize(count);
    for (ModelAssetVent& v : vents) {
        v.pos = readVec3(r);
        v.dir = readVec3(r);
        v.size = r.get<float>();
    }
    return r.good();
}

}  // namespace

std::optional<ModelAsset> parseModelAsset(std::vector<uint8_t> bytes) {
    mm::ByteReader r(std::move(bytes));
    if (!r.magic("MMMA")) return std::nullopt;
    const uint32_t version = r.get<uint32_t>();
    if (version != PLAIN_VERSION && version != TEXTURED_VERSION) return std::nullopt;
    ModelAsset asset;
    const uint32_t lods = r.get<uint32_t>(), parts = r.get<uint32_t>();
    if (!r.good() || lods == 0 || lods > MAX_LODS || parts > MAX_PARTS) return std::nullopt;
    asset.lodCount = int(lods);
    asset.parts.resize(parts);
    for (ModelAssetPart& part : asset.parts)
        if (!readPart(r, version == TEXTURED_VERSION, lods, part)) return std::nullopt;
    if (!readVents(r, asset.vents) || r.left() != 0) return std::nullopt;
    return asset;
}

std::optional<ModelAsset> loadModelAsset(const std::string& path) {
    std::vector<uint8_t> bytes = mm::readFileBytes(path);
    if (bytes.empty()) return std::nullopt;
    return parseModelAsset(std::move(bytes));
}

std::string modelAssetDir() {
    const char* env = std::getenv("MM_ASSETS");
    return std::string(env && *env ? env : MM_SOURCE_ASSETS) + "/models";
}

const std::optional<ModelAsset>& cachedModelAsset(const std::string& relativePath) {
    static std::mutex lock;
    static std::map<std::string, std::optional<ModelAsset>> cache;
    const std::lock_guard<std::mutex> guard(lock);
    auto [it, inserted] = cache.try_emplace(relativePath);
    if (inserted) it->second = loadModelAsset(modelAssetDir() + "/" + relativePath);
    return it->second;
}

int resolveSlot(int slot, const MaterialRoles& roles) {
    switch (slot) {
        case ROLE_PRIMARY: return roles.primary;
        case ROLE_ACCENT: return roles.accent;
        case ROLE_STRAP: return roles.strap;
        default: return slot;
    }
}

}  // namespace game
