#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace mm {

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
