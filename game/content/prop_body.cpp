#include "game/content/prop_body.hpp"

#include <algorithm>
#include <string_view>

namespace game {
using namespace mm;

namespace {
using Shape = PropBody::Shape;

struct SolidDecoration {
    const char* name;
    PropBody body;
};

constexpr PropBody WHOLE{};
constexpr PropBody pole(float radius, float height, float aside = 0) { return {Shape::Pole, radius, height, aside, false}; }
constexpr PropBody trunk(float radius, float height) { return {Shape::Pole, radius, height, 0, true}; }

constexpr SolidDecoration DECORATIONS[] = {
    {"prop_planter_baroque", WHOLE},
    {"prop_planter_iron", WHOLE},
    {"prop_planter_botanical", WHOLE},
    {"prop_planter_atoxic", WHOLE},
    {"prop_hedge_trimmed", WHOLE},
    {"prop_fungus_cluster", WHOLE},
    {"prop_barrels", WHOLE},
    {"prop_crates", WHOLE},
    {"prop_bench", WHOLE},
    {"prop_notice_board", WHOLE},
    {"prop_cargo_crate_stack", WHOLE},
    {"prop_steam_grate_vent", WHOLE},
    {"prop_tool_rack_workbench", WHOLE},
    {"prop_laundry_line_posts", WHOLE},
    {"prop_coal_heap_barrow", WHOLE},
    {"prop_scrap_heap_shrine", WHOLE},
    {"prop_crystal_sampler_station", WHOLE},
    {"prop_milk_churn_cart", WHOLE},
    {"prop_filter_mask_stand", WHOLE},
    {"prop_telescope_stand", WHOLE},
    {"prop_lobster_pot_pile", WHOLE},
    {"prop_newspaper_kiosk", WHOLE},
    {"prop_specimen_cabinet", WHOLE},
    {"prop_scarecrow_haystack", WHOLE},
    {"prop_mushroom_giant", WHOLE},
    {"prop_ship", WHOLE},
    {"prop_lamp_post", pole(0.12f, 3.8f)},
    {"prop_banner", pole(0.09f, 7.0f)},
    {"prop_lantern_arch", pole(0.12f, 6.0f, 4.62f)},
    {"prop_tree_soot", trunk(0.22f, 3.0f)},
    {"prop_tree_autumn", trunk(0.20f, 3.0f)},
    {"prop_tree_a", trunk(0.26f, 3.0f)},
    {"prop_tree_b", trunk(0.22f, 3.0f)},
    {"prop_tree_c", trunk(0.30f, 3.0f)},
    {"prop_tree_botanical", trunk(0.34f, 3.0f)},
    {"prop_tree_coastal", trunk(0.25f, 3.0f)},
    {"prop_cypress", trunk(0.45f, 7.0f)},
    {"prop_conifer", trunk(0.25f, 7.0f)},
    {"balcony", WHOLE},
    {"chimney", WHOLE},
    {"dormer", WHOLE},
    {"crown_spire", WHOLE},
    {"crown_stack", WHOLE},
    {"crown_turret", WHOLE},
    {"crown_cupola", WHOLE},
    {"crown_dome", WHOLE},
    {"crest", WHOLE},
    {"roofprop_vents", WHOLE},
    {"roofprop_garden", WHOLE},
    {"roofprop_laundry", WHOLE},
    {"roofprop_pigeons", WHOLE},
};

std::string_view pieceName(const std::string& glb) {
    std::string_view name = glb;
    name.remove_prefix(name.find_last_of('/') + 1);
    return name.substr(0, name.find_last_of('.'));
}

std::string_view withoutWidth(std::string_view name) {
    const size_t last = name.find_last_not_of("0123456789");
    return last != std::string_view::npos && last + 1 < name.size() && name[last] == '_' ? name.substr(0, last) : name;
}
}

std::optional<PropBody> bodyOfDecoration(const AuthoredProp& prop) {
    if (prop.collides || prop.walkable || !prop.visible || prop.lod == LOD_SHELL) return std::nullopt;
    const std::string_view name = withoutWidth(pieceName(prop.glb));
    const auto* found = std::find_if(std::begin(DECORATIONS), std::end(DECORATIONS), [&](const SolidDecoration& d) { return name == d.name; });
    if (found == std::end(DECORATIONS)) return std::nullopt;
    return found->body;
}

}
