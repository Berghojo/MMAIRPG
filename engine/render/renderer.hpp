#pragma once
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/jobs.hpp"
#include "engine/core/profiler.hpp"
#include "engine/gfx/gpu.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/render/art_style.hpp"
#include "engine/render/atmosphere.hpp"
#include "engine/render/camera.hpp"
#include "engine/render/effect_shape.hpp"
#include "engine/render/screen_drama.hpp"
#include "engine/render/bounce_field.hpp"
#include "engine/render/gaslight.hpp"
#include "engine/render/grass.hpp"
#include "engine/render/ground_lane.hpp"
#include "engine/render/ibl.hpp"
#include "engine/render/material_arrays.hpp"
#include "engine/render/lod_fade.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/pbr_material.hpp"
#include "engine/render/vegetation.hpp"
#include "engine/render/static_props.hpp"
#include "engine/terrain/terrain_renderer.hpp"

namespace mm {

struct Environment {
    Vec3 sunDir{0.4f, 0.7f, 0.3f};  // towards the sun (below the horizon at night)
    float cloudCoverage = 0.3f;
    Vec2 windDir{1, 0};
    float windStrength = 1;
    // steam-city atmosphere (defaults = the plain daytime look)
    float wetness = 0;            // 0 dry .. 1 soaked streets (darker porous albedo, glossy, puddles)
    float haze = 0;               // lamp-haze scattering per metre (halos around point lights), e.g. 0.02
    float fogDensity = 1;         // multiplier of the height fog
    Vec3 fogTint{1, 1, 1};        // multiplier of the fog inscatter colour (soot: brownish grey)
    Vec3 lightTint{1, 1, 1};
    Vec3 wallTint{1, 1, 1};
    float rain = 0;
    float overcast = 0;
    float sunlight = 1;
    float lampLevel = 1;          // 0..1 brightness of the static point-light set (gas lamps lit at dusk)
};

struct BlowPicture {
    float darkness = 0;
    Vec3 at;
};

enum class Standing : uint8_t { Neutral, Calm, Hero, Foe, Own };

/** A dynamic mesh instance (characters, weapons, props) with a simple PBR material. */
/** Dynamic material of a figure's afterimage: albedo = ink, emissive = 1 fresh .. 0 gone (`AFTERIMAGE`, DYNAMIC_FS). */
constexpr int AFTERIMAGE_MATERIAL = 12;
/** A giant see-through spirit of light around a figure: albedo = its light, emissive = presence 0..1 (SPIRIT_FS, drawn over the finished scene). */
constexpr int SPIRIT_MATERIAL = 13;
/** A body frozen solid or a likeness of ice: no colour of its own is left (`ICE_BODY`, DYNAMIC_FS); emissive = flash of a hit. */
constexpr int ICE_MATERIAL = 14;
/** An even colour without cloth, wear or any other pattern of its own: floors and walls of the training rooms. */
constexpr int PLAIN_MATERIAL = 15;

struct DynamicInstance {
    MeshHandle mesh;
    /** What the instance casts into the shadow cascades: a lighter mesh than `mesh` (indexCount 0 = `mesh` itself). */
    MeshHandle shadowMesh;
    bool castsShadow = true;
    Mat4 model;
    Vec3 albedo{0.5f, 0.5f, 0.5f};  // linear
    float roughness = 0.6f;
    float metallic = 0;
    float emissive = 0;
    int material = 0;
    Standing standing = Standing::Neutral;
    float seed = 0;
    /** >= 0: skinned mesh, its bone indices start here in Renderer::bones (`model` is ignored). */
    int boneBase = -1;
    /** The matrix in front of the palette holds the drift of hanging cloth (its translation, metres at the hem). */
    bool flowing = false;
    int detailLayer = -1;
    bool hideTop = false, hideShorts = false;
    float muscleRelief = 0;
    float brows = 0;        // eyebrow opacity (detail alpha)
    Vec3 browColour{0.05f, 0.04f, 0.035f};  // linear
    float lips = 0;      // lipstick opacity on the detail texture's lip mask
    Vec3 lipColour;      // linear
    /**
     * Surface relief: layer of the character material arrays (Renderer::setCharacterMaterials), < 0 none.
     * Sampled triplanar in the mesh's bind space with `surfaceScale` tiles per metre; skin with a
     * detailLayer tiles it in the body UVs instead (`surfaceScale` tiles per UV unit).
     */
    int surfaceLayer = -1;
    float surfaceScale = 20;
    float surfaceDepth = 1;  // normal strength (0 flat .. 1 as baked .. 2 exaggerated)
    /**
     * Piece colours: vertices tagged with piece k (vertex byte g = k, 1..PIECES; characters tag their armour slot + 1)
     * take pieceColours[k - 1] instead of `albedo` when bit k - 1 of pieceMask is set. Not on skin with a detailLayer
     * (its lipstick and brows use the same instance attributes).
     */
    static constexpr int PIECES = 6;
    std::array<Vec3, PIECES> pieceColours{};  // linear
    uint8_t pieceMask = 0;
};

struct PbrDrawItem {
    MeshHandle mesh;
    MeshHandle shadowMesh;
    uint32_t materialId = 0;
    Mat4 model;
    int boneBase = -1;
    bool castsShadow = true;
    bool isCharacter = false;
    bool shadowOnly = false;
    Vec3 boundsCenter{0, 0, 0};
    float boundsRadius = -1.0f;
    std::array<Vec3, 4> dyeColors{};
    uint8_t dyeMask = 0;
    uint32_t flags = 0;
    uint8_t ruin = 0;
    Vec3 drift;
};

constexpr uint32_t PBR_LOOMING = 2;
constexpr uint32_t PBR_FOE = 4;
constexpr uint32_t PBR_FADING = 8;
constexpr int PBR_FLASH_SHIFT = 16, PBR_HEAT_SHIFT = 24;
constexpr uint32_t PBR_ICE = 1u << 31;  // the heat bits say how far the body is frozen instead
/** One model of the streamed world this frame; `item` stays owned by the world stream. */
struct PbrSceneRef {
    const PbrDrawItem* item = nullptr;
    uint8_t ruin = 0, fade = FADE_SOLID;
    bool castsShadow = true, shadowOnly = false;
};

constexpr uint8_t RUIN_ANY = 255;
constexpr int MAX_RUINS = 160;
constexpr int MAX_HELD_GROUNDS = 8;

/** Ground an enemy faction has taken: the houses in it wear its paint. */
struct HeldGround {
    Vec2 at;
    float radius = 0, share = 1;
    Vec3 tone;
    int motif = 0;
};

struct RuinCut {
    Vec2 at, half;
    float yaw = 0, level = 0, roughness = 1, corners = 1;
    Vec2 lean;
    float base = 0;
};

struct ReflectionProbe {
    Vec3 center;
    float fadeRadius = 8.0f;
    Vec3 boxMin;
    Vec3 boxMax;
    Vec3 tint{1.0f, 1.0f, 1.0f};
    float intensity = 1.0f;
};

struct GroundMarker {
    enum Shape { Circle = 0, Ring = 1, Cone = 2, Lane = 3 };
    enum Pattern { Plain = 0, Spokes = 1, Stripes = 2, Arcs = 3, Scorch = 4, Shade = 5, Outline = 6, Blessing = 7, Workplace = 8, Plainly = 9, OwnRing = 10 };
    Vec3 center;
    float radius = 3, inner = 0, halfAngle = 0.5f, yaw = 0;
    int shape = Circle;
    Vec3 color{1.0f, 0.35f, 0.08f};
    float progress = 0;
    int pattern = Plain;
    GroundFigure figure = GroundFigure::None;
    float width = 2, bend = 0;
    bool backdrop = false;
};

struct Particle {
    Vec3 pos;
    float size = 0.1f;
    Vec3 color{1, 1, 1};
    float alpha = 1;
    bool additive = false;
    Vec3 stretch;        // metres the particle is drawn out along its way
    bool glint = false;  // a twinkling four-pointed star instead of a soft dot
};

enum class Quality { Potato, Low, Medium, High, Ultra };
const char* qualityName(Quality q);
bool parseQuality(const std::string& s, Quality& q);

struct RenderSettings {
    bool shadows = true, ssao = true, ssr = true, bloom = true, lensEffects = true, fxaa = true, taa = true, sharpen = true, grass = true, vegetation = true;
    bool city = true;
    bool authoredScene = false;
    bool skinScatter = true, lensFlare = true;
    float shadowDistance = 280.0f;
    float exposureBias = 1.0f;
    float fixedExposure = 0.0f;
    bool studio = false;
    float studioScale = 1.0f;
    Vec3 studioBackground{0.074f, 0.077f, 0.082f};
    ArtStyle style;
    float renderScale = 1.0f;
    int shadowCascades = 4;
    int shadowSize = 2048;
    int shadowPcfTaps = 16;
    int vegetationShadowCascades = 4;
    bool terrainDetail = true;
    float vegetationLod = 1.0f;
    float vegetationDistance = 1.0f;
    bool vegetationShadowLod1 = false;
    float grassRadius = 38.0f, grassNearRadius = 12.0f, grassCell = 0.15f;
    /** VRAM for material textures in MiB (applied by the game at load time: largest mips are dropped until
     *  every set fits, see texbudget::chooseSkips) and streaming upload bytes per frame in MiB. */
    int textureBudgetMB = 2048;
    int textureUploadMB = 32;
    /** Terrain parallax occlusion mapping: fade-out distance in metres, 0 = off. */
    float terrainParallax = 24.0f;
    // clustered point lights, lamp haze volume, steam pool
    GaslightSettings gaslight;
    /** Playtest lighting: albedo under a flat sky/ground ambient (playtestAmbient), no sun, shadows, SSAO, reflections,
     *  gas lights, haze, contact shadows or bloom. The full lighting stays behind this switch. */
    bool playtestLighting = false;
    float playtestAmbient = 1.0f;
    float glassInteriorDistance = 140.0f;
    /** How many of the lamps nearest to the hero cast shadows at night. */
    int lampShadows = 3;
    /** Scales the distances at which streamed buildings, decoration and interiors appear. */
    float worldDetail = 1.0f;
    /** Streamed models with a smaller radius on screen (internal pixels) are left out. */
    float smallestPixels = 0.7f;
    bool occlusion = true;
    /** Traced sky visibility and bounced sun and lamp light around the player (BounceField). */
    bool bounceLight = true;

    bool shadowsOn() const { return shadows && !playtestLighting; }
    bool skinScatterOn() const { return skinScatter && !playtestLighting; }
    bool ssaoOn() const { return ssao && !playtestLighting; }
    bool ssrOn() const { return ssr && !playtestLighting && !studio; }
    bool bloomOn() const { return bloom && !playtestLighting; }
    bool lensFlareOn() const { return lensEffects && lensFlare && bloomOn() && !studio; }
    bool taaOn() const { return taa && fxaa && !studio && !playtestLighting; }

    /** Potato/Low target ~60 fps at 720p on 2015-era iGPUs (Intel HD 520 class). */
    static RenderSettings preset(Quality q);
};

struct RenderStats {
    size_t terrainNodes = 0, vegetationInstances = 0, vegetationCells = 0, dynamicInstances = 0;
    size_t dynamicDraws = 0, dynamicShadowDraws = 0;  // indirect commands (distinct meshes) of the camera and shadow lists
    int64_t dynamicTriangles = 0, dynamicShadowTriangles = 0;
    int cascadesUpdated = 0;
    bool skyUpdated = false;
    GaslightStats gaslight;  // cap hits (3 frames late)
};

class Renderer {
public:
    static constexpr int CASCADES = 4;
    static constexpr int UNDERCITY_TILE_UNIFORMS = 8;

    Renderer(JobSystem& jobs, const Heightfield& hf, MeshPool& meshes, MaterialArrays terrainMaterials, MaterialArrays vegetationMaterials,
             std::vector<VegetationType> vegTypes, std::vector<PlacementRule> rules);
    ~Renderer();

    int internalExtent(int outputExtent) const;
    void render(Camera& cam, const Environment& env, float dt, const std::vector<DynamicInstance>& dynamic,
                const std::vector<Particle>& particles, int width, int height);
    /** Point the camera looks at (the player): foliage in between is dithered away. */
    Vec3 focus;
    /** Ground telegraphs drawn this frame (filled by the game before render()). */
    std::vector<GroundMarker> markers;
    std::vector<EffectShape> effects;
    ScreenDrama drama;
    ElementalGlass elementalGlass;
    /** Skinning matrices (animated world * inverse bind) of this frame, see DynamicInstance::boneBase. */
    std::vector<Mat4> bones;

    RenderSettings settings;
    GpuTimers& gpuTimers() { return timers_; }
    CpuProfiler& cpuProfiler() { return cpu_; }
    const RenderStats& stats() const { return stats_; }
    VegetationSystem& vegetation() { return *vegetation_; }
    GrassSystem& grass() { return *grass_; }
    gl::GLuint uiQuad() const { return quad_; }
    /** Forces every shadow cascade to be re-rendered next frame (teleports, big sun jumps). */
    void invalidateShadows() { forceCascades_ = true; }
    /** Instanced city modules (static_props) with their material arrays (texture units 16-18). */
    void setCity(std::vector<StaticPropType> types, const std::vector<StaticInstance>& instances, MaterialArrays materials);
    void updateCityInstances(const std::vector<StaticInstance>& instances);
    /** Points every VAO that reads the shared mesh pool at its buffers again (after MeshPool::upload). */
    void rebindMeshPool();
    void reloadWorld(JobSystem& jobs, const Heightfield& hf, std::vector<VegetationType> vegTypes, std::vector<PlacementRule> rules);
    StaticProps* city() { return city_.get(); }
    /** Static point lights (gas lamps, braziers): uploaded once, culled and clustered on the GPU per frame. */
    void setPointLights(const std::vector<PointLight>& lights) { gaslight_->setLights(lights); }
    /** Steam vents: the particle pool is laid out once, simulated and lit in a compute shader. */
    void setSteamEmitters(const std::vector<SteamEmitter>& emitters) { gaslight_->setEmitters(emitters); }
    BounceField& bounceField() { return *bounce_; }
    /** Position of the sun between the baked day slices (0 .. BOUNCE_SUNS - 1). */
    float bounceSlice = 0;
    BlowPicture blow;
    /** Per-frame extra lights (muzzle / furnace flashes), filled by the game before render(). */
    std::vector<PointLight> dynamicLights;
    /** Skin detail array sampled by skin with a detailLayer: per body layer rgb = albedo multiplier x0.5,
     * a = eyebrows; the shared last layer holds eyelash strands (a) and the lip mask (r). */
    void setSkinDetail(GpuTexture t, int layers) {
        skinDetail_ = std::move(t);
        skinLayers_ = layers;
    }
    /** Relief of the skin detail body layers (BC5 tangent-space normals in the body UVs, binding 11). */
    void setSkinNormal(GpuTexture t, int layers) {
        skinNormal_ = std::move(t);
        skinNormalLayers_ = layers;
    }
    void setSkinMuscle(GpuTexture t, int layers) {
        skinMuscle_ = std::move(t);
        skinMuscleLayers_ = layers;
    }
    void setSkinUnderwear(GpuTexture material, GpuTexture normal, int layers) {
        skinUnderwear_ = std::move(material);
        skinUnderwearNormal_ = std::move(normal);
        skinUnderwearLayers_ = layers;
    }
    void setFacePaint(GpuTexture paint, int layers) {
        facePaint_ = std::move(paint);
        facePaintLayers_ = layers;
    }
    void setHeadPaint(GpuTexture paint, int layers) {
        headPaint_ = std::move(paint);
        headPaint_.clampToEdge();
        headPaintLayers_ = layers;
    }
    void setEffectTakes(GpuTexture takes) { effectTakes_ = std::move(takes); }
    void setLensFrost(GpuTexture frost) {
        lensFrost_ = std::move(frost);
        lensFrost_.clampToEdge();
    }
    void setFaceRelief(GpuTexture relief, int layers) {
        faceRelief_ = std::move(relief);
        faceReliefLayers_ = layers;
    }
    void setCharacterMaterials(MaterialArrays m);
    void setUndercityMaterials(MaterialArrays m);
    void setDistrictTheme(int theme) { districtTheme_ = theme; }
    PbrMaterialLibrary& pbrMaterials() { return *pbrMaterials_; }
    IblEnvironment& ibl() { return *ibl_; }
    std::vector<PbrDrawItem> pbrItems;
    std::vector<PbrSceneRef> staticPbrScene;
    std::vector<RuinCut> ruins;
    std::vector<HeldGround> heldGrounds;
    Vec4 cameraCutaway{0.0f, 0.0f, 0.0f, 0.0f};
    std::function<float(float, float, float)> groundHeightFn;
    void setReflectionProbes(const std::vector<ReflectionProbe>& probes);
    void setIblConfig(Vec3 groundBounce, float intensity);
    void setCustomSkyTexture(const std::string& pngPath);
    void setCustomSkyGain(float gain) { customSkyGain_ = gain; }
    void clearCustomSkyTexture();

private:
    struct FrameUbo {
        Mat4 view, proj, viewProj, invViewProj;
        Vec4 camPos, sunDir, sunColor, fog, viewport, wind, seed;
        Mat4 shadowMat[4];
        Vec4 cascadeSplits, cascadeTexel, misc, focus;
        Vec4 lightGrid, lightDepth, weather, fogTint, wallTint;
    };
    struct DynGpu {  // per-instance attributes 5-11, 14, 15 of the dynamic meshes
        Mat4 m;
        Vec4 albedoRough, material, skin, lips, surface;
    };
    /** What the passes of one frame share. */
    struct FrameState {
        int w = 0, h = 0, postW = 0, postH = 0, outW = 0, outH = 0;
        float dt = 0, time = 0, night = 0, dusk = 0, lampLevel = 0, camAlt = 0;
        bool city = false, gasLights = false, gasHaze = false;
        Vec3 lightTint{1, 1, 1};
    };
    void applySettings();
    void uploadFrameUniforms(const Camera& cam, const Environment& env, FrameState& f);
    const ArtStyle& activeStyle() const;
    bool usesCustomSky() const;
    void uploadStyleUniforms();
    struct DynamicList {
        std::vector<const DynamicInstance*> sorted;
        std::vector<DynGpu> data;
        std::vector<DrawElementsCmd> cmds;
        size_t dataOffset = 0, cmdOffset = 0;
        size_t firstTwoSided = 0;
        int64_t tris = 0;
    };
    void prepareDynamic(const std::vector<DynamicInstance>& dynamic);
    enum class DynamicPass { Main, Shadow, Spirit, Own };
    static bool belongsTo(const DynamicInstance& d, DynamicPass pass);
    void buildDynamicList(DynamicList& list, DynamicPass pass);
    /** Whether hot effects shiver what stands behind them; costs one copy of the picture. */
    bool bendsAir() const { return settings.skinScatter; }
    void drawSpirits();
    void drawOwnHeroThroughOthers();
    void drawDynamic(const DynamicList& list, size_t first, size_t last, int64_t tris);
    void runCompute(const Camera& cam, const Environment& env, const FrameState& f);
    void renderShadows(const FrameState& f);
    void renderScene(const Camera& cam, const FrameState& f);
    void renderLighting(const Camera& cam, const FrameState& f);
    void buildHiZ(int w, int h);
    void renderForward(const Camera& cam, const std::vector<Particle>& particles, const FrameState& f);
    void renderPost(const Camera& cam, const FrameState& f);
    void uploadDrama(const Camera& cam) const;
    void drawLensFlare();
    void createTargets(int w, int h, int postW, int postH);
    static uint32_t jitterPhases(const FrameState& f);
    float textureMipBias() const;
    void createShadowMap(int size);
    void computeCascades(const Camera& cam, Vec3 sunDir);
    void drawFullscreen();
    void drawWater();
    bool steamActive() const;

    struct PbrInstanceGpu {
        Vec4 row0, row1, row2;
        int32_t boneBase, materialIdx, flags, extra;
    };
    struct PbrEntry {
        uint64_t key;
        const PbrDrawItem* item;
        uint8_t ruin, fade;
        bool ownItem;
    };
    struct PbrGroup {
        uint32_t materialId, firstCommand, commandCount;
        bool doubleSided, isCharacter, masked, solidCaster;
    };
    struct PbrBounds {
        Vec4 center, half;
    };
    struct PbrList {
        std::vector<PbrEntry> entries;
        std::vector<PbrInstanceGpu> instances;
        std::vector<DrawElementsCmd> commands;
        std::vector<PbrGroup> groups;
        std::vector<uint32_t> commandOf;
        std::vector<PbrBounds> bounds;
        size_t instanceOffset = 0, commandOffset = 0;
        int64_t triangles = 0;
    };
    struct PlacedModel {
        uint32_t mesh;
        Mat4 model;
    };
    enum class PbrPass { Main, Shadow, Glass };
    bool grassGrows() const;
    void createPbrBuffers();
    void createFarthestDepth(int w, int h);
    void buildFarthestDepth();
    void ensureInstanceNumbers(size_t count);
    const Mat4* previousModel(const PbrDrawItem& d) const;
    void rememberPbrModels();
    int32_t pushPbrExtra(const PbrDrawItem& d, bool ownItem);
    uint64_t pbrSortKey(const PbrDrawItem& d, uint8_t ruin, PbrPass pass) const;
    void collectPbr(PbrList& list, PbrPass pass, int cascade);
    void buildPbrList(PbrList& list, PbrPass pass, int cascade);
    void preparePbr();
    void bindPbrInstances(const PbrList& list);
    void applyRuins(Shader& shader) const;
    void applyHeldGround(Shader& shader) const;
    void drawPbrShadow(const PbrList& list, const float* lightViewProj);
    void drawPbrGroups(Shader& shader, const PbrList& list, gl::GLuint commands, size_t commandOffset, PbrPass pass);
    void drawPbrDirect(Shader& shader, const PbrList& list, PbrPass pass);
    void prepareOcclusionPasses(const PbrList& list);
    void cullOccluded(const PbrList& list, const Mat4& occluderViewProj, float zNear, bool secondPass);
    void drawPbrMain(const Camera& cam, int hasPrevBones, const FrameState& f);
    void drawGlass(const FrameState& f);
    PbrList pbrMainList_, pbrGlassList_;
    std::array<PbrList, CASCADES> pbrShadowList_;
    std::array<PbrList, LAMP_SHADOWS> pbrLampList_;
    std::vector<PbrEntry> pbrSortScratch_;
    std::vector<Vec4> pbrExtras_;
    std::vector<PlacedModel> prevPbrModels_;
    std::vector<DrawElementsCmd> occlusionCommands_;
    Buffer instanceNumbers_, culledCommands_, visibleInstances_;
    GpuTexture farthestDepth_;
    bool occludersKnown_ = false;
    std::unique_ptr<Shader> farthestDepth_s_, occlusionCull_;

    std::unique_ptr<IblEnvironment> ibl_;
    std::unique_ptr<PbrMaterialLibrary> pbrMaterials_;
    std::unique_ptr<Shader> pbrMain_, pbrShadow_, pbrShadowSolid_, pbrGlass_;
    gl::GLuint pbrVao_ = 0;
    Buffer probeSsbo_;
    Vec3 iblBounce_{0.18f, 0.14f, 0.10f};
    float iblIntensity_ = 1.0f;
    GpuTexture customSky_;
    bool hasCustomSky_ = false;
    float customSkyGain_ = 2.4f;

    const Heightfield& hf_;
    MeshPool& meshes_;
    std::unique_ptr<TerrainRenderer> terrain_;
    std::unique_ptr<VegetationSystem> vegetation_;
    std::vector<StaticPropType> cityTypes_;
    std::unique_ptr<StaticProps> city_;
    MaterialArrays cityMaterials_;
    std::unique_ptr<Shader> cityMain_, cityShadow_;
    int districtTheme_ = 0;
    std::unique_ptr<GrassSystem> grass_;
    std::unique_ptr<Atmosphere> atmosphere_;
    std::unique_ptr<Gaslight> gaslight_;
    std::unique_ptr<BounceField> bounce_;
    void setBounceUniforms(Shader& shader, float lampLevel) const;
    std::unique_ptr<RingBuffer> ring_;
    GpuTimers timers_;
    CpuProfiler cpu_;
    RenderStats stats_;

    MaterialArrays vegMaterials_;
    GpuTexture skinDetail_, skinNormal_, skinMuscle_, skinUnderwear_, skinUnderwearNormal_, facePaint_, faceRelief_, headPaint_, effectTakes_, lensFrost_;
    int skinLayers_ = 0, skinNormalLayers_ = 0, skinMuscleLayers_ = 0, skinUnderwearLayers_ = 0, facePaintLayers_ = 0, faceReliefLayers_ = 0, headPaintLayers_ = 0;
    MaterialArrays charMaterials_;
    MaterialArrays underMaterials_;
    GpuTexture shadowMap_;
    std::array<std::unique_ptr<FrameTarget>, CASCADES> shadowFbo_;
    std::array<Mat4, CASCADES> cascadeMat_;
    std::array<float, CASCADES> cascadeEnd_{}, cascadeTexel_{};
    std::array<Frustum, CASCADES> cascadeFrustum_;
    void createLampShadows();
    void chooseShadowLamps(const Environment& env, const FrameState& f);
    void renderLampShadows();
    GpuTexture lampShadowMap_;
    std::array<std::unique_ptr<FrameTarget>, LAMP_SHADOWS> lampShadowFbo_;
    std::array<Mat4, LAMP_SHADOWS> lampMat_;
    std::array<Frustum, LAMP_SHADOWS> lampFrustum_;
    bool forceCascades_ = true;
    Vec3 lastLightDir_{0, 1, 0};
    uint64_t frame_ = 0;
    double time_ = 0;

    static constexpr int HIZ_LEVELS = 6;
    int width_ = 0, height_ = 0, postWidth_ = 0, postHeight_ = 0;
    int shadowSize_ = 0, activeCascades_ = 0, hizLevels_ = 1;
    bool aoCleared_ = false;
    GpuTexture direct_, ambient_, gbuf_, velocity_, depth_, depthCopy_, hiz_, ao_, aoBlur_, ssgi_, ssgiBlur_, resolved_, sceneCopy_, airShift_, lum_, exposure_, lens_, flare_, ldr_;
    std::array<GpuTexture, 2> taaHistory_;
    std::vector<GpuTexture> bloom_;
    std::unique_ptr<FrameTarget> mainFbo_, depthCopyFbo_, aoFbo_, aoBlurFbo_, ssgiFbo_, ssgiBlurFbo_, resolveFbo_, sceneCopyFbo_, effectFbo_, lumFbo_, lensFbo_, flareFbo_, ldrFbo_;
    std::array<std::unique_ptr<FrameTarget>, 2> taaFbo_;
    std::vector<std::unique_ptr<FrameTarget>> bloomFbo_;
    Mat4 prevViewProj_;
    Vec3 prevCamEye_{0, 0, 0};
    std::vector<Mat4> prevBones_;
    int taaIndex_ = 0;
    bool taaValid_ = false;

    std::unique_ptr<Shader> marker_;
    std::unique_ptr<Shader> effect_;
    gl::GLuint effectVao_ = 0;
    std::vector<float> effectData_;
    std::vector<uint32_t> effectOrder_;
    bool airShifted_ = false;
    void drawEffects(const Camera& cam, const FrameState& f);
    void gatherAirShift(const FrameState& f);
    std::unique_ptr<Shader> resolve_, ssao_, aoBlur_s_, hizCopy_, hizDown_, ssgi_s_, ssgiBlur_s_, ssr_, taa_, dof_, skinScatter_, luminance_, exposureCs_, prefilter_, down_, up_, lensFlare_, tonemap_, fxaa_, water_,
        particle_, vegMain_, vegShadow_, dynMain_, dynShadow_, spirit_, veiled_;
    // per-frame scratch, kept to avoid reallocating every frame
    const std::vector<DynamicInstance>* dynamic_ = nullptr;
    DynamicList dynMainList_, dynShadowList_, spiritList_, ownList_;
    std::vector<float> particleData_;
    gl::GLuint emptyVao_ = 0, dynVao_ = 0, particleVao_ = 0, waterVao_ = 0, quad_ = 0;
    Buffer waterVbo_, waterIbo_;
    gl::GLsizei waterIndices_ = 0;
};

}  // namespace mm
