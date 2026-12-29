#include "engine/render/bounce_field.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace mm {
namespace {
constexpr gl::GLenum TEXTURE_3D = 0x806F, TEXTURE_WRAP_R = 0x8072;
constexpr unsigned GROUND_UNIT = 28, SKY_UNIT = 29, SUN_UNIT = 30, LAMP_UNIT = 31;

int wrapped(int cell, int count) { return ((cell % count) + count) % count; }

gl::GLuint volume(int columns, int layers) {
    gl::GLuint id = 0;
    gl::CreateTextures(TEXTURE_3D, 1, &id);
    gl::TextureStorage3D(id, 1, gl::RGBA16F, columns, columns, layers);
    gl::TextureParameteri(id, gl::TEXTURE_MIN_FILTER, gl::LINEAR);
    gl::TextureParameteri(id, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
    gl::TextureParameteri(id, gl::TEXTURE_WRAP_S, gl::REPEAT);
    gl::TextureParameteri(id, gl::TEXTURE_WRAP_T, gl::REPEAT);
    gl::TextureParameteri(id, TEXTURE_WRAP_R, gl::CLAMP_TO_EDGE);
    return id;
}
}  // namespace

BounceField::BounceField(JobSystem& jobs) : jobs_(jobs), slots_(size_t(COLUMNS) * COLUMNS), ground_(slots_.size()) {
    gl::CreateTextures(gl::TEXTURE_2D, 1, &groundTex_);
    gl::TextureStorage2D(groundTex_, 1, gl::RG32F, COLUMNS, COLUMNS);
    gl::TextureParameteri(groundTex_, gl::TEXTURE_MIN_FILTER, gl::LINEAR);
    gl::TextureParameteri(groundTex_, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
    gl::TextureParameteri(groundTex_, gl::TEXTURE_WRAP_S, gl::REPEAT);
    gl::TextureParameteri(groundTex_, gl::TEXTURE_WRAP_T, gl::REPEAT);
    skyTex_ = volume(COLUMNS, BOUNCE_LAYERS);
    sunTex_ = volume(COLUMNS, BOUNCE_LAYERS * BOUNCE_SUNS);
    lampTex_ = volume(COLUMNS, BOUNCE_LAYERS);
    requests_.reserve(slots_.size());
    finished_.reserve(BATCH);
    uploading_.reserve(BATCH);
}

BounceField::~BounceField() {
    pause();
    for (gl::GLuint* tex : {&groundTex_, &skyTex_, &sunTex_, &lampTex_}) gl::DeleteTextures(1, tex);
}

size_t BounceField::slotOf(int x, int z) { return size_t(wrapped(z, COLUMNS)) * COLUMNS + size_t(wrapped(x, COLUMNS)); }

void BounceField::pause() {
    released_ = true;
    jobs_.wait(running_);
    released_ = false;
}

bool BounceField::release() {
    released_ = !running_.done();
    return !released_;
}

void BounceField::forgetAround(Vec2 place, float radius) {
    for (size_t k = 0; k < slots_.size(); ++k) {
        Slot& s = slots_[k];
        const Vec2 middle{(float(s.x) + 0.5f) * CELL, (float(s.z) + 0.5f) * CELL};
        if (!s.valid || length(middle - place) > radius) continue;
        s.valid = false;
        missing_ = true;
    }
}

void BounceField::invalidate() {
    pause();
    finished_.clear();
    for (Slot& s : slots_) s.valid = false;
    std::fill(ground_.begin(), ground_.end(), Vec2{});
    groundDirty_ = missing_ = true;
}

void BounceField::setWorld(const MeshCollisionBvh* world, std::vector<PointLight> lamps, const std::array<Vec3, BOUNCE_SUNS>& suns, float fallbackGround) {
    invalidate();
    world_ = world;
    lamps_ = LampGrid(std::move(lamps));
    suns_ = suns;
    fallbackGround_ = fallbackGround;
    placed_ = false;
    timed_ = world != nullptr;
    started_ = std::chrono::steady_clock::now();
}

void BounceField::moveWindow() {
    const int x = int(std::floor(centre_.x / CELL)), z = int(std::floor(centre_.z / CELL));
    if (placed_ && x == cellX_ && z == cellZ_) return;
    cellX_ = x;
    cellZ_ = z;
    placed_ = missing_ = true;
    for (size_t k = 0; k < slots_.size(); ++k) {
        Slot& s = slots_[k];
        const bool inside = s.x >= x - COLUMNS / 2 && s.x < x + COLUMNS / 2 && s.z >= z - COLUMNS / 2 && s.z < z + COLUMNS / 2;
        if (!s.valid || inside) continue;
        s.valid = false;
        ground_[k] = {};
        groundDirty_ = true;
    }
}

void BounceField::requestMissing() {
    if (!missing_ || released_ || !running_.done()) return;
    requests_.clear();
    for (int z = cellZ_ - COLUMNS / 2; z < cellZ_ + COLUMNS / 2; ++z)
        for (int x = cellX_ - COLUMNS / 2; x < cellX_ + COLUMNS / 2; ++x)
            if (!slots_[slotOf(x, z)].valid) requests_.push_back({x, z, (x - cellX_) * (x - cellX_) + (z - cellZ_) * (z - cellZ_)});
    missing_ = !requests_.empty();
    if (!missing_ && timed_) {
        timed_ = false;
        std::printf("Streulicht: %d Messsaeulen nach %.0f ms\n", COLUMNS * COLUMNS,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started_).count());
    }
    const size_t count = std::min<size_t>(requests_.size(), BATCH);
    std::partial_sort(requests_.begin(), requests_.begin() + std::ptrdiff_t(count), requests_.end(),
                      [](const Request& a, const Request& b) { return a.distance2 < b.distance2; });
    for (size_t k = 0; k < count; ++k)
        jobs_.runBackground(running_, [this, r = requests_[k]] {
            if (released_) return;
            const float x = (float(r.x) + 0.5f) * CELL, z = (float(r.z) + 0.5f) * CELL;
            const BounceColumn column = bakeBounceColumn(*world_, lamps_, suns_, x, z, fallbackGround_);
            const std::lock_guard<std::mutex> lock(mutex_);
            finished_.push_back({r.x, r.z, column});
        });
}

void BounceField::uploadFinished() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        uploading_.swap(finished_);
    }
    for (const Finished& f : uploading_) {
        const size_t slot = slotOf(f.x, f.z);
        slots_[slot] = {f.x, f.z, true};
        ground_[slot] = {f.column.ground, 1.0f};
        groundDirty_ = true;
        const int x = wrapped(f.x, COLUMNS), z = wrapped(f.z, COLUMNS);
        gl::TextureSubImage3D(skyTex_, 0, x, z, 0, 1, 1, BOUNCE_LAYERS, gl::RGBA, gl::FLOAT, f.column.sky.data());
        gl::TextureSubImage3D(lampTex_, 0, x, z, 0, 1, 1, BOUNCE_LAYERS, gl::RGBA, gl::FLOAT, f.column.lamps.data());
        gl::TextureSubImage3D(sunTex_, 0, x, z, 0, 1, 1, BOUNCE_LAYERS * BOUNCE_SUNS, gl::RGBA, gl::FLOAT, f.column.suns.data());
    }
    uploading_.clear();
    if (!groundDirty_) return;
    gl::TextureSubImage2D(groundTex_, 0, 0, 0, COLUMNS, COLUMNS, gl::RG, gl::FLOAT, ground_.data());
    groundDirty_ = false;
}

void BounceField::follow(Vec3 centre) {
    if (!world_) return;
    centre_ = centre;
    uploadFinished();
    moveWindow();
    requestMissing();
}

void BounceField::complete() {
    if (!world_) return;
    jobs_.hurryBackground(true);
    do {
        jobs_.wait(running_);
        follow(centre_);
    } while (missing_);
    jobs_.hurryBackground(false);
}

void BounceField::bind() const {
    gl::BindTextureUnit(GROUND_UNIT, groundTex_);
    gl::BindTextureUnit(SKY_UNIT, skyTex_);
    gl::BindTextureUnit(SUN_UNIT, sunTex_);
    gl::BindTextureUnit(LAMP_UNIT, lampTex_);
}

}  // namespace mm
