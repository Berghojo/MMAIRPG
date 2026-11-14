#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace mm {

/** How a tile is represented in the 3D voxel world. */
enum class Shape : uint8_t {
    Floor,   // solid column, top at ground height
    Wall,    // column raised by wallHeight
    Liquid,  // bed one level down + surface (transparent unless emissive)
    Cross,   // two crossed sprite quads (plants, crystals) on the `under` ground
    Decal,   // flat sprite on the `under` ground
    Model,   // custom geometry from a registered model callback, on the `under` ground
};

struct TileLight {
    uint32_t color = 0xffffff;  // 0xRRGGBB
    float radius = 6;           // tiles
    float intensity = 1;
    float flicker = 0;          // 0 steady .. 1 torch
};

/** Fields in declaration order (C++20 designated initializers must follow it). */
struct TileDefInput {
    std::string name;
    /** Atlas sprite: its cells are variants, or animation frames if `animated`. */
    std::string sprite;
    bool solid = false;
    /** Blocks line of sight. */
    bool opaque = false;
    /** Casts light shadows (defaults to `opaque`). */
    std::optional<bool> shadow;
    bool animated = false;
    /** Sprite used when the tile below is not a wall (3/4 front face). */
    std::string face;
    /** Tile drawn underneath (transparent sprites); "auto" = copy a walkable neighbour. */
    std::string under;
    float jitter = 0;  // random per-tile brightness variation
    bool liquid = false;
    std::optional<TileLight> light;
    uint32_t mapColor = 0;

    // ---- 3D representation -------------------------------------------------
    Shape shape = Shape::Floor;
    /** Top texture (default: sprite). */
    std::string top;
    /** Side texture of the topmost block (default: face, else top). */
    std::string side;
    /** Side texture of lower blocks (default: side). */
    std::string sideLower;
    float wallHeight = 0;
    /** Model callback name (Shape::Model, or extra geometry for any shape). */
    std::string model;
    /** Self-illumination strength (HDR, feeds bloom). */
    float emissive = 0;
    /** Vertex tint 0xRRGGBB. */
    uint32_t tint = 0xffffff;
};

struct TileDef : TileDefInput {
    uint8_t id = 0;
    bool castsShadow = false;
};

/** Up to 256 tile types (chunks store tiles as bytes). Registration order = wire ids. */
class TileRegistry {
public:
    uint8_t add(TileDefInput input);
    const TileDef& get(uint8_t id) const { return defs_[id < defs_.size() ? id : 0]; }
    uint8_t id(const std::string& name) const;
    const std::vector<TileDef>& defs() const { return defs_; }
    size_t size() const { return defs_.size(); }

    std::array<uint8_t, 256> solid{};
    std::array<uint8_t, 256> opaque{};
    std::array<uint8_t, 256> shadow{};
    /** Fallback ground for `under = "auto"` tiles. */
    uint8_t defaultGround = 0;

private:
    std::vector<TileDef> defs_;
    std::unordered_map<std::string, uint8_t> byName_;
};

}  // namespace mm
