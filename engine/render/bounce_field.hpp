#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <mutex>
#include <vector>

#include "engine/core/jobs.hpp"
#include "engine/gfx/gpu.hpp"
#include "engine/world/bounce_bake.hpp"

namespace mm {

/**
 * Bounced light around the player: a square window of probe columns, stored as a ring (a column keeps its texel while the
 * window moves). Background jobs trace the missing columns, nearest first.
 */
class BounceField {
public:
    explicit BounceField(JobSystem& jobs);
    ~BounceField();
    BounceField(const BounceField&) = delete;
    BounceField& operator=(const BounceField&) = delete;

    /** `world` must outlive the field or be replaced first; nullptr switches it off. */
    void setWorld(const MeshCollisionBvh* world, std::vector<PointLight> lamps, const std::array<Vec3, BOUNCE_SUNS>& suns, float fallbackGround);
    /** Waits for running jobs; call before the world changes. */
    void pause();
    /** Asks running jobs to end without waiting for them; true = the world may be changed right now. */
    bool release();
    /** Forgets all columns. */
    void invalidate();
    /** Forgets the columns around a place, e.g. after a building fell there. Only while no job runs. */
    void forgetAround(Vec2 place, float radius);
    void follow(Vec3 centre);
    /** Blocks until the whole window is traced (screenshots). */
    void complete();
    void bind() const;
    bool active() const { return world_ != nullptr; }
    Vec3 centre() const { return centre_; }

private:
    static constexpr int COLUMNS = 64, BATCH = 48;
    static constexpr float CELL = 4.0f;

    struct Slot {
        int x = 0, z = 0;
        bool valid = false;
    };
    struct Request {
        int x, z, distance2;
    };
    struct Finished {
        int x, z;
        BounceColumn column;
    };
    static size_t slotOf(int x, int z);
    void moveWindow();
    void requestMissing();
    void uploadFinished();

    JobSystem& jobs_;
    JobSystem::Counter running_;
    std::atomic<bool> released_{false};
    const MeshCollisionBvh* world_ = nullptr;
    LampGrid lamps_;
    std::array<Vec3, BOUNCE_SUNS> suns_{};
    float fallbackGround_ = 0;
    Vec3 centre_;
    int cellX_ = 0, cellZ_ = 0;
    std::chrono::steady_clock::time_point started_;
    bool timed_ = false;
    bool placed_ = false, missing_ = false, groundDirty_ = false;
    std::vector<Slot> slots_;
    std::vector<Vec2> ground_;
    std::vector<Request> requests_;
    std::mutex mutex_;
    std::vector<Finished> finished_, uploading_;
    gl::GLuint groundTex_ = 0, skyTex_ = 0, sunTex_ = 0, lampTex_ = 0;
};

}  // namespace mm
