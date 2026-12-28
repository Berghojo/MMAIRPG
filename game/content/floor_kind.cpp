#include "game/content/floor_kind.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace game {

namespace {
struct FloorName {
    std::string_view begins;
    FloorKind kind;
};
constexpr std::array FLOOR_NAMES{
    FloorName{"ashlar", FloorKind::Stone},   FloorName{"cobble", FloorKind::Stone},    FloorName{"flagstone", FloorKind::Stone},
    FloorName{"brick", FloorKind::Stone},    FloorName{"slate", FloorKind::Stone},     FloorName{"roof_tile", FloorKind::Stone},
    FloorName{"rock", FloorKind::Stone},     FloorName{"plaster", FloorKind::Stone},   FloorName{"iron", FloorKind::Metal},
    FloorName{"brass", FloorKind::Metal},    FloorName{"copper", FloorKind::Metal},    FloorName{"reactor", FloorKind::Metal},
    FloorName{"rail", FloorKind::Metal},     FloorName{"planks", FloorKind::Wood},     FloorName{"timber", FloorKind::Wood},
    FloorName{"wooden", FloorKind::Wood},    FloorName{"painted_wooden", FloorKind::Wood},
    FloorName{"grass", FloorKind::Grass},    FloorName{"field", FloorKind::Grass},     FloorName{"straw", FloorKind::Grass},
    FloorName{"foliage", FloorKind::Grass},  FloorName{"dirt", FloorKind::Dirt},       FloorName{"ballast", FloorKind::Dirt},
    FloorName{"water", FloorKind::Water},    FloorName{"boards", FloorKind::Wood},     FloorName{"bark", FloorKind::Wood},
    FloorName{"amber_window", FloorKind::Glass}, FloorName{"glass", FloorKind::Glass}, FloorName{"lamp_glow", FloorKind::Glass},
    FloorName{"neon", FloorKind::Glass},     FloorName{"fungus", FloorKind::Grass},    FloorName{"fabric", FloorKind::Grass},
    FloorName{"wallpaper", FloorKind::Stone}};
}  // namespace

FloorKind floorKindOf(const std::string& materialName) {
    const auto found = std::find_if(FLOOR_NAMES.begin(), FLOOR_NAMES.end(), [&](const FloorName& name) { return materialName.starts_with(name.begins); });
    return found == FLOOR_NAMES.end() ? FloorKind::Unknown : found->kind;
}

}  // namespace game
