#pragma once
// GASLIGHT: GPU-driven clustered point lights, lamp haze (froxel volume) and steam particles.
// Every per-frame step runs in compute shaders; the CPU only uploads the static sets once.
#include <memory>
#include <vector>

#include "engine/gfx/gpu.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/render/camera.hpp"
#include "engine/render/gaslight_math.hpp"
#include "engine/render/lamp_shadow.hpp"

namespace mm {

/** Per-frame cap hits (read back 3 frames late, no stall); shown in the F3 profiler. */
struct GaslightStats {
    int visible = 0;           // lights that passed the cull
    int dropped = 0;           // beyond MAX_VISIBLE / the sort capacity (the farthest ones)
    int clusterOverflows = 0;  // clusters whose list was full (dropped their farthest lights)
};

struct GaslightSettings {
    int clusterZ = 32;
    float clusterFar = 320.0f;
    int lightsPerCluster = 256;
    int hazeTile = 10;
    int hazeSlices = 4;
    int steamParticles = 20480;
    bool steamHalfRes = false;
};

class Gaslight {
public:
    static constexpr int MAX_VISIBLE = 8192;
    static constexpr int CLUSTERS_X = 16, CLUSTERS_Y = 9;
    static_assert(MAX_VISIBLE <= CLUSTER_LIST_MAX_INDEX + 1, "cluster lists pack visible-light indices in 16 bits");
    static constexpr int SORT_CAP = 8192;
    static constexpr int MAX_SOURCES = 65536;
    static_assert(SORT_CAP >= MAX_VISIBLE && (SORT_CAP & (SORT_CAP - 1)) == 0, "bitonic sort needs a power of two");

    Gaslight();
    ~Gaslight();
    void setLights(const std::vector<PointLight>& lights);
    void setEmitters(const std::vector<SteamEmitter>& emitters);

    /** Picks this frame's shadow casting lamps around the hero; `count` 0 = none. */
    const ShadowLamps& chooseShadows(const Vec3& focus, int count);
    const ShadowLamps& shadowLamps() const { return shadowLamps_; }

    /** Grid of this frame (from the settings); call before filling the frame UBO. */
    void configure(const GaslightSettings& s, float haze, bool volumetricSun = false);
    const ClusterGrid& grid() const { return grid_; }
    int stride() const { return stride_; }
    /** Any point light this frame (static set lit or dynamic lights)? */
    bool lightsActive(size_t dynamic, float lampLevel) const { return (staticCount_ > 0 && lampLevel > 0) || dynamic > 0; }
    bool hazeActive() const { return hazeOn_; }
    int hazeSub() const { return settings_.hazeSlices; }
    int hazeTile() const { return settings_.hazeTile; }
    bool steamActive() const { return steamCount_ > 0; }
    const GaslightStats& stats() const { return stats_; }

    /** Light culling + cluster lists (needs the frame UBO bound). Binds SSBO 7 and 8. */
    void buildClusters(RingBuffer& ring, const Frustum& frustum, const std::vector<PointLight>& dynamic, float lampLevel);
    /** Lamp haze volume (after buildClusters); binds it to texture unit 15. */
    void buildHaze();
    void bindHaze() const;
    /** Steam simulation + lighting (needs shadow map at 6 and sky at 7). */
    void simulateSteam(float dt);
    /** Steam billboards into the half/full-res WBOIT targets, composited over the bound scene target. */
    void drawSteam(int w, int h, gl::GLuint sceneFbo, gl::GLuint emptyVao);
    /** Binds empty buffers at 7/8 so shaders never read an unbound SSBO. */
    void bindEmpty();

private:
    void createSteamTargets(int w, int h);
    void rebuildSteam();

    GaslightSettings settings_;
    ClusterGrid grid_;
    int stride_ = 0;
    bool hazeOn_ = false;
    std::unique_ptr<Shader> cull_, sort_, cluster_, haze_, steamSim_, steam_, composite_;
    Buffer staticLights_, visible_, clusters_, steam_buf_;
    int staticCount_ = 0;
    std::vector<PointLight> placedLights_;
    ShadowLamps shadowLamps_{};
    Buffer readback_;  // 4 frames x header (uvec4), persistently mapped
    const uint32_t* readbackPtr_ = nullptr;
    unsigned frame_ = 0;
    GaslightStats stats_;
    gl::GLuint hazeTex_ = 0;
    int hazeW_ = 0, hazeH_ = 0, hazeD_ = 0;
    std::vector<SteamEmitter> emitters_;
    std::vector<Vec4> dynScratch_;
    int steamCount_ = 0, steamPool_ = 0;
    GpuTexture steamAccum_, steamWeight_;
    std::unique_ptr<FrameTarget> steamFbo_;
    int steamW_ = 0, steamH_ = 0;
};

}  // namespace mm
