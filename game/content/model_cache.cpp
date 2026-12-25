#include "game/content/model_cache.hpp"
#include "game/content/relic_looks.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

#ifdef _WIN32
#include <windows.h>
#endif

#include "engine/core/bytes.hpp"
#include "engine/core/jobs.hpp"
#include "game/content/humanbody.hpp"
#include "game/content/model_asset.hpp"
#if __has_include("character_code_stamp.hpp")
#include "character_code_stamp.hpp"
#else
inline constexpr uint64_t MM_CHARACTER_CODE_STAMP = 0ull;
#endif

namespace game {

uint64_t meshKey(Appearance a) {
    a.colours.fill(0);
    a.beardColour = 0;
    return a.hash();
}

// ------------------------------------------------------------------ disk format
namespace {
constexpr char MAGIC[4] = {'M', 'M', 'C', 'M'};
constexpr uint32_t MAX_COUNT = 1u << 22;  // vertices / indices per mesh
constexpr uint32_t MAX_BONES = 256, MAX_RIGID = 64;

using mm::ByteReader;
using mm::ByteWriter;

void putMesh(ByteWriter& w, const mm::MeshData& m) {
    w.array(m.vertices);
    w.array(m.indices);
    w.array(m.skin);
}

bool getMesh(ByteReader& r, mm::MeshData& m) {
    if (!r.array(m.vertices, MAX_COUNT) || !r.array(m.indices, MAX_COUNT) || !r.array(m.skin, MAX_COUNT)) return false;
    if (!m.skin.empty() && m.skin.size() != m.vertices.size()) return false;
    if (m.indices.size() % 3) return false;
    for (uint32_t i : m.indices)
        if (i >= m.vertices.size()) return false;
    for (const mm::MeshVertex& v : m.vertices)  // character meshes: metres around the root
        if (!std::isfinite(v.px) || !std::isfinite(v.py) || !std::isfinite(v.pz) || std::abs(v.px) > 10 || std::abs(v.py) > 10 ||
            std::abs(v.pz) > 10)
            return false;
    return true;
}

bool finite(const mm::Mat4& m) {
    for (float f : m.m)
        if (!std::isfinite(f)) return false;
    return true;
}
}  // namespace

bool saveModel(const std::string& path, uint64_t key, uint64_t stamp, const CharacterModel& m) {
    ByteWriter w;
    w.bytes(MAGIC, sizeof MAGIC);
    w.put(MODEL_FILE_VERSION);
    w.put(key);
    w.put(stamp);
    w.put(int32_t(m.lodCount));
    for (int l = 0; l < m.lodCount; ++l)
        for (const mm::MeshData& s : m.lods[size_t(l)].slots) putMesh(w, s);
    w.put(uint32_t(m.rigid.size()));
    for (const RigidPart& p : m.rigid) {
        w.put(int32_t(p.bone));
        w.put(int32_t(p.slot));
        w.put(p.local);
        w.put(int32_t(p.stowBone)), w.put(p.stowLocal), w.put(uint8_t(p.reach));
        w.put(p.motion), w.put(p.hand), w.put(p.pivot), w.put(p.axis), w.put(p.amount);
        for (const mm::MeshData& l : p.lods) putMesh(w, l);
    }
    w.put(uint32_t(m.vents.size()));
    for (const WeaponVent& v : m.vents) w.put(int32_t(v.part)), w.put(v.pos), w.put(v.dir), w.put(v.size);
    w.put(uint32_t(m.skel.size()));
    for (const mm::Bone& b : m.skel.bones()) {
        w.put(uint32_t(b.name.size()));
        w.bytes(b.name.data(), b.name.size());
        w.put(int32_t(b.parent));
        w.put(b.offset);
    }
    w.array(m.inverseBind);
    w.put(m.face);
    w.put(uint32_t(0x454e4421));  // "END!"
    static std::atomic<uint32_t> serial{0};
    const std::string tmp = path + ".tmp" + std::to_string(serial++) + "-" +
                            std::to_string(uint64_t(std::chrono::steady_clock::now().time_since_epoch().count()) % 1000000007u);
    {
        std::ofstream f(tmp, std::ios::binary);
        if (!f) return false;
        f.write(reinterpret_cast<const char*>(w.b.data()), std::streamsize(w.b.size()));
        if (!f) return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec) std::filesystem::remove(tmp, ec);
    return !ec;
}

bool loadModel(const std::string& path, uint64_t key, uint64_t stamp, CharacterModel& out) {
    ByteReader r(mm::readFileBytes(path));
    if (!r.magic(MAGIC) || r.get<uint32_t>() != MODEL_FILE_VERSION || r.get<uint64_t>() != key || r.get<uint64_t>() != stamp) return false;
    CharacterModel m;
    m.lodCount = r.get<int32_t>();
    if (!r.good() || m.lodCount < 1 || m.lodCount > CharacterModel::LODS) return false;
    for (int l = 0; l < m.lodCount; ++l)
        for (mm::MeshData& s : m.lods[size_t(l)].slots)
            if (!getMesh(r, s)) return false;
    const uint32_t rigid = r.get<uint32_t>();
    if (!r.good() || rigid > MAX_RIGID) return false;
    m.rigid.resize(rigid);
    for (RigidPart& p : m.rigid) {
        p.bone = r.get<int32_t>();
        p.slot = r.get<int32_t>();
        p.local = r.get<mm::Mat4>();
        p.stowBone = r.get<int32_t>();
        p.stowLocal = r.get<mm::Mat4>();
        const uint8_t reach = r.get<uint8_t>();
        if (!r.good() || !finite(p.stowLocal) || reach > uint8_t(StowReach::LowBack)) return false;
        p.reach = StowReach(reach);
        p.motion = r.get<uint8_t>(), p.hand = r.get<uint8_t>();
        p.pivot = r.get<mm::Vec3>(), p.axis = r.get<mm::Vec3>(), p.amount = r.get<float>();
        if (!r.good() || p.slot < 0 || p.slot >= SLOT_COUNT || !finite(p.local) || p.motion > 3 || p.hand > RELIC_MEDAL_HAND || !std::isfinite(p.amount) ||
            !std::isfinite(p.pivot.x + p.pivot.y + p.pivot.z + p.axis.x + p.axis.y + p.axis.z))
            return false;
        for (mm::MeshData& l : p.lods)
            if (!getMesh(r, l)) return false;
    }
    const uint32_t vents = r.get<uint32_t>();
    if (!r.good() || vents > MAX_RIGID) return false;
    m.vents.resize(vents);
    for (WeaponVent& v : m.vents) {
        v.part = r.get<int32_t>(), v.pos = r.get<mm::Vec3>(), v.dir = r.get<mm::Vec3>(), v.size = r.get<float>();
        if (!r.good() || v.part < 0 || v.part >= int32_t(rigid) || !std::isfinite(v.pos.x + v.pos.y + v.pos.z + v.dir.x + v.dir.y + v.dir.z + v.size))
            return false;
    }
    const uint32_t bones = r.get<uint32_t>();
    if (!r.good() || bones == 0 || bones > MAX_BONES) return false;
    for (uint32_t i = 0; i < bones; ++i) {
        const uint32_t len = r.get<uint32_t>();
        if (!r.good() || len > 64) return false;
        std::string name = r.str(len);
        const int32_t parent = r.get<int32_t>();
        const mm::Vec3 off = r.get<mm::Vec3>();
        if (!r.good() || parent >= int32_t(i) || parent < -1 || !std::isfinite(off.x) || !std::isfinite(off.y) || !std::isfinite(off.z)) return false;
        m.skel.add(name, parent, off);
    }
    if (!r.array(m.inverseBind, MAX_BONES) || m.inverseBind.size() != bones) return false;
    for (const mm::Mat4& x : m.inverseBind)
        if (!finite(x)) return false;
    m.face = r.get<FaceRig>();
    if (!r.good() || m.face.headBone < -1 || m.face.headBone >= int(bones)) return false;
    for (const RigidPart& p : m.rigid)
        if (p.bone < 0 || p.bone >= int(bones) || p.stowBone < -1 || p.stowBone >= int(bones)) return false;
    for (int l = 0; l < m.lodCount; ++l)
        for (const mm::MeshData& s : m.lods[size_t(l)].slots)
            for (const mm::SkinInfluence& k : s.skin)
                for (uint8_t b : k.bone)
                    if (b >= bones + m.face.bones()) return false;
    if (r.get<uint32_t>() != 0x454e4421u || !r.good() || r.left() != 0) return false;
    out = std::move(m);
    return true;
}

uint64_t fileHash(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return 0;
    uint64_t h = 1469598103934665603ull;
    char buf[1 << 16];
    while (f) {
        f.read(buf, sizeof buf);
        for (std::streamsize i = 0; i < f.gcount(); ++i) h = (h ^ uint8_t(buf[i])) * 1099511628211ull;
    }
    return h;
}

uint64_t modelAssetsHash() {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::vector<fs::path> files;
    for (fs::recursive_directory_iterator it(modelAssetDir(), ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec) && (it->path().extension() == ".mmm" || it->path().extension() == ".mmb" || it->path().extension() == ".mmh")) files.push_back(it->path());
    std::sort(files.begin(), files.end());
    uint64_t h = 0;
    for (const fs::path& f : files) h = (h ^ fileHash(f.string())) * 1099511628211ull;
    return h;
}

uint64_t characterBuildStamp(const std::string&) {
    uint64_t h = 0x9e3779b97f4a7c15ull ^ MODEL_FILE_VERSION;
    h = (h ^ MM_CHARACTER_CODE_STAMP) * 1099511628211ull;
    h = (h ^ fileHash(humanAssetDir() + "/makehuman.mhb")) * 1099511628211ull;
    h = (h ^ fileHash(humanAssetDir() + "/underwear.mhu")) * 1099511628211ull;
    h = (h ^ fileHash(humanBodyShapePath())) * 1099511628211ull;
    return (h ^ modelAssetsHash()) * 1099511628211ull;
}

std::string currentExecutablePath() {
#ifdef _WIN32
    std::wstring path(MAX_PATH, wchar_t(0));
    for (;;) {
        const DWORD written = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
        if (written == 0) return {};
        if (written < path.size()) {
            path.resize(written);
            return std::filesystem::path(path).string();
        }
        path.resize(path.size() * 2);
    }
#else
    return "/proc/self/exe";
#endif
}

std::string defaultModelCacheDir() {
    namespace fs = std::filesystem;
    fs::path dir;
#ifdef _WIN32
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) dir = fs::path(local) / "mmairpg";
    else return {};
#else
    const char* xdg = std::getenv("XDG_CACHE_HOME");
    const char* home = std::getenv("HOME");
    if (xdg && *xdg) dir = fs::path(xdg) / "mmairpg";
    else if (home && *home) dir = fs::path(home) / ".cache" / "mmairpg";
    else return {};
#endif
    std::error_code ec;
    fs::create_directories(dir, ec);
    return ec ? std::string() : dir.string();
}

// ------------------------------------------------------------------ cache

int ModelCache::add(const Appearance& a) {
    const uint64_t key = meshKey(a);
    if (const auto it = index_.find(key); it != index_.end()) return it->second;
    Entry e;
    e.look = a;
    e.look.colours.fill(0);
    entries_.push_back(std::move(e));
    const int i = int(entries_.size()) - 1;
    index_.emplace(key, i);
    return i;
}

int ModelCache::find(const Appearance& a) const {
    const auto it = index_.find(meshKey(a));
    return it == index_.end() ? -1 : it->second;
}

void ModelCache::build(mm::JobSystem* jobs, int lods) {
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<int> todo;
    for (size_t i = 0; i < entries_.size(); ++i)
        if (!entries_[i].model) todo.push_back(int(i));
    // one model per job: sculpting is ~1 s each and deterministic, so the order does not matter
    std::atomic<int> loaded{0}, sculpted{0};
    auto one = [&](int k) {
        Entry& e = entries_[size_t(todo[size_t(k)])];
        const uint64_t key = meshKey(e.look);
        char name[64];
        std::snprintf(name, sizeof name, "/npc-%016llx.mmc", static_cast<unsigned long long>(key));
        const std::string path = dir_.empty() ? std::string() : dir_ + name;
        auto m = std::make_unique<CharacterModel>();
        if (!path.empty() && loadModel(path, key, stamp_, *m) && m->lodCount >= lods) {
            ++loaded;
        } else {
            BuildOptions o;
            o.lods = lods;
            o.policy = policy_;
            *m = buildCharacter(e.look, o);
            ++sculpted;
            if (!path.empty()) saveModel(path, key, stamp_, *m);
        }
        e.model = std::move(m);
    };
    if (jobs) jobs->parallelFor(int(todo.size()), 1, [&](int b, int en) {
        for (int k = b; k < en; ++k) one(k);
    });
    else
        for (int k = 0; k < int(todo.size()); ++k) one(k);
    loaded_ = loaded, sculpted_ = sculpted;
    buildMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

}  // namespace game
