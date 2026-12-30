#include "game/content/garment_asset.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <span>
#include <string>
#include <tuple>

#include "engine/core/bytes.hpp"
#include "game/content/humanbody.hpp"
#include "game/content/items.hpp"
#include "game/content/relic_looks.hpp"

namespace game {

namespace {

using mm::MeshData;
using mm::MeshVertex;
using mm::SkinInfluence;
using mm::Vec3;

constexpr uint32_t GARMENT_BINDING_VERSION = 1;
constexpr uint32_t MAX_BODY_VERTICES = 1u << 20;
constexpr float GARMENT_CREASE_DEGREES = 40.0f;
constexpr float LINING_AO = 0.38f;

enum class Fit : uint8_t { Any, Masculine, Feminine };

struct GarmentEntry {
    ItemId item;
    Fit fit;
    const char* name;
};

constexpr GarmentEntry GARMENTS[] = {
    {IT_GUNNER_JACKET, Fit::Masculine, "outfits/schuetze_duster_m"},
    {IT_GUNNER_JACKET, Fit::Feminine, "outfits/schuetze_duster_f"},
    {IT_GUNNER_BODICE, Fit::Feminine, "outfits/schuetze_bodice_f"},
    {IT_DUSTER, Fit::Masculine, "outfits/schuetze_duster_m"},
    {IT_DUSTER, Fit::Feminine, "outfits/schuetze_duster_f"},
    {IT_SHORT_DUSTER, Fit::Feminine, "outfits/schuetze_bodice_f"},
    {IT_ARMOURED_DUSTER, Fit::Masculine, "outfits/schuetze_duster_m"},
    {IT_ARMOURED_DUSTER, Fit::Feminine, "outfits/schuetze_duster_f"},
    {IT_OUTLAW_TRENCH, Fit::Masculine, "outfits/schuetze_duster_m"},
    {IT_OUTLAW_TRENCH, Fit::Feminine, "outfits/schuetze_duster_f"},
    {IT_FIELD_COAT, Fit::Masculine, "outfits/feldscher_coat_m"},
    {IT_FIELD_COAT, Fit::Feminine, "outfits/feldscher_coat_f"},
    {IT_SHORT_FIELD_COAT, Fit::Feminine, "outfits/feldscher_bodice_f"},
    {IT_APOTHECARY_CORSET, Fit::Feminine, "outfits/feldscher_bodice_f"},
    {IT_LEATHER_ARMOUR, Fit::Masculine, "outfits/klinge_leathers_m"},
    {IT_LEATHER_ARMOUR, Fit::Feminine, "outfits/klinge_leathers_f"},
    {IT_LEATHER_BUSTIER, Fit::Feminine, "outfits/klinge_bustier_f"},
    {IT_SHADOW_HARNESS, Fit::Feminine, "outfits/klinge_bustier_f"},
    {IT_PLATED_HORN, Fit::Masculine, "outfits/bollwerk_undersuit_m"},
    {IT_PLATED_HORN, Fit::Feminine, "outfits/bollwerk_undersuit_f"},
    {IT_DREADNOUGHT_PLATE, Fit::Masculine, "outfits/bollwerk_undersuit_m"},
    {IT_DREADNOUGHT_PLATE, Fit::Feminine, "outfits/bollwerk_undersuit_f"},
    {IT_PLATE_BUSTIER, Fit::Feminine, "outfits/bollwerk_bustier_f"},
    {IT_MARKSMAN_COAT, Fit::Masculine, "outfits/set_schuetze_coat_m"},
    {IT_MARKSMAN_COAT, Fit::Feminine, "outfits/set_schuetze_coat_f"},
    {IT_MARKSMAN_TROUSERS, Fit::Masculine, "outfits/set_schuetze_trousers_m"},
    {IT_MARKSMAN_TROUSERS, Fit::Feminine, "outfits/set_schuetze_trousers_f"},
    {IT_MARKSMAN_BOOTS, Fit::Masculine, "outfits/set_schuetze_boots_m"},
    {IT_MARKSMAN_BOOTS, Fit::Feminine, "outfits/set_schuetze_boots_f"},
    {IT_MARKSMAN_PAULDRONS, Fit::Masculine, "outfits/set_schuetze_pauldrons_m"},
    {IT_MARKSMAN_PAULDRONS, Fit::Feminine, "outfits/set_schuetze_pauldrons_f"},
    {IT_BULWARK_COAT, Fit::Masculine, "outfits/set_bollwerk_coat_m"},
    {IT_BULWARK_COAT, Fit::Feminine, "outfits/set_bollwerk_coat_f"},
    {IT_BULWARK_TROUSERS, Fit::Masculine, "outfits/set_bollwerk_trousers_m"},
    {IT_BULWARK_TROUSERS, Fit::Feminine, "outfits/set_bollwerk_trousers_f"},
    {IT_BULWARK_BOOTS, Fit::Masculine, "outfits/set_bollwerk_boots_m"},
    {IT_BULWARK_BOOTS, Fit::Feminine, "outfits/set_bollwerk_boots_f"},
    {IT_BULWARK_PAULDRONS, Fit::Masculine, "outfits/set_bollwerk_pauldrons_m"},
    {IT_BULWARK_PAULDRONS, Fit::Feminine, "outfits/set_bollwerk_pauldrons_f"},
    {IT_MEDIC_COAT, Fit::Masculine, "outfits/set_feldscher_coat_m"},
    {IT_MEDIC_COAT, Fit::Feminine, "outfits/set_feldscher_coat_f"},
    {IT_MEDIC_TROUSERS, Fit::Masculine, "outfits/set_feldscher_trousers_m"},
    {IT_MEDIC_TROUSERS, Fit::Feminine, "outfits/set_feldscher_trousers_f"},
    {IT_MEDIC_BOOTS, Fit::Masculine, "outfits/set_feldscher_boots_m"},
    {IT_MEDIC_BOOTS, Fit::Feminine, "outfits/set_feldscher_boots_f"},
    {IT_MEDIC_PAULDRONS, Fit::Masculine, "outfits/set_feldscher_pauldrons_m"},
    {IT_MEDIC_PAULDRONS, Fit::Feminine, "outfits/set_feldscher_pauldrons_f"},
    {IT_SHADE_COAT, Fit::Masculine, "outfits/set_klinge_coat_m"},
    {IT_SHADE_COAT, Fit::Feminine, "outfits/set_klinge_coat_f"},
    {IT_SHADE_TROUSERS, Fit::Masculine, "outfits/set_klinge_trousers_m"},
    {IT_SHADE_TROUSERS, Fit::Feminine, "outfits/set_klinge_trousers_f"},
    {IT_SHADE_BOOTS, Fit::Masculine, "outfits/set_klinge_boots_m"},
    {IT_SHADE_BOOTS, Fit::Feminine, "outfits/set_klinge_boots_f"},
    {IT_SHADE_PAULDRONS, Fit::Masculine, "outfits/set_klinge_pauldrons_m"},
    {IT_SHADE_PAULDRONS, Fit::Feminine, "outfits/set_klinge_pauldrons_f"},
    {IT_COPPER_MARKSMAN_COAT, Fit::Masculine, "outfits/kupfer_schuetze_coat_m"},
    {IT_COPPER_MARKSMAN_COAT, Fit::Feminine, "outfits/kupfer_schuetze_coat_f"},
    {IT_COPPER_MARKSMAN_TROUSERS, Fit::Masculine, "outfits/kupfer_schuetze_trousers_m"},
    {IT_COPPER_MARKSMAN_TROUSERS, Fit::Feminine, "outfits/kupfer_schuetze_trousers_f"},
    {IT_COPPER_MARKSMAN_BOOTS, Fit::Masculine, "outfits/kupfer_schuetze_boots_m"},
    {IT_COPPER_MARKSMAN_BOOTS, Fit::Feminine, "outfits/kupfer_schuetze_boots_f"},
    {IT_COPPER_MARKSMAN_PAULDRONS, Fit::Masculine, "outfits/kupfer_schuetze_pauldrons_m"},
    {IT_COPPER_MARKSMAN_PAULDRONS, Fit::Feminine, "outfits/kupfer_schuetze_pauldrons_f"},
    {IT_COPPER_BULWARK_COAT, Fit::Masculine, "outfits/kupfer_bollwerk_coat_m"},
    {IT_COPPER_BULWARK_COAT, Fit::Feminine, "outfits/kupfer_bollwerk_coat_f"},
    {IT_COPPER_BULWARK_TROUSERS, Fit::Masculine, "outfits/kupfer_bollwerk_trousers_m"},
    {IT_COPPER_BULWARK_TROUSERS, Fit::Feminine, "outfits/kupfer_bollwerk_trousers_f"},
    {IT_COPPER_BULWARK_BOOTS, Fit::Masculine, "outfits/kupfer_bollwerk_boots_m"},
    {IT_COPPER_BULWARK_BOOTS, Fit::Feminine, "outfits/kupfer_bollwerk_boots_f"},
    {IT_COPPER_BULWARK_PAULDRONS, Fit::Masculine, "outfits/kupfer_bollwerk_pauldrons_m"},
    {IT_COPPER_BULWARK_PAULDRONS, Fit::Feminine, "outfits/kupfer_bollwerk_pauldrons_f"},
    {IT_COPPER_MEDIC_COAT, Fit::Masculine, "outfits/kupfer_feldscher_coat_m"},
    {IT_COPPER_MEDIC_COAT, Fit::Feminine, "outfits/kupfer_feldscher_coat_f"},
    {IT_COPPER_MEDIC_TROUSERS, Fit::Masculine, "outfits/kupfer_feldscher_trousers_m"},
    {IT_COPPER_MEDIC_TROUSERS, Fit::Feminine, "outfits/kupfer_feldscher_trousers_f"},
    {IT_COPPER_MEDIC_BOOTS, Fit::Masculine, "outfits/kupfer_feldscher_boots_m"},
    {IT_COPPER_MEDIC_BOOTS, Fit::Feminine, "outfits/kupfer_feldscher_boots_f"},
    {IT_COPPER_MEDIC_PAULDRONS, Fit::Masculine, "outfits/kupfer_feldscher_pauldrons_m"},
    {IT_COPPER_MEDIC_PAULDRONS, Fit::Feminine, "outfits/kupfer_feldscher_pauldrons_f"},
    {IT_COPPER_SHADE_COAT, Fit::Masculine, "outfits/kupfer_klinge_coat_m"},
    {IT_COPPER_SHADE_COAT, Fit::Feminine, "outfits/kupfer_klinge_coat_f"},
    {IT_COPPER_SHADE_TROUSERS, Fit::Masculine, "outfits/kupfer_klinge_trousers_m"},
    {IT_COPPER_SHADE_TROUSERS, Fit::Feminine, "outfits/kupfer_klinge_trousers_f"},
    {IT_COPPER_SHADE_BOOTS, Fit::Masculine, "outfits/kupfer_klinge_boots_m"},
    {IT_COPPER_SHADE_BOOTS, Fit::Feminine, "outfits/kupfer_klinge_boots_f"},
    {IT_COPPER_SHADE_PAULDRONS, Fit::Masculine, "outfits/kupfer_klinge_pauldrons_m"},
    {IT_COPPER_SHADE_PAULDRONS, Fit::Feminine, "outfits/kupfer_klinge_pauldrons_f"},
    {IT_ROYAL_MARKSMAN_COAT, Fit::Masculine, "outfits/koenig_schuetze_coat_m"},
    {IT_ROYAL_MARKSMAN_COAT, Fit::Feminine, "outfits/koenig_schuetze_coat_f"},
    {IT_ROYAL_MARKSMAN_TROUSERS, Fit::Masculine, "outfits/koenig_schuetze_trousers_m"},
    {IT_ROYAL_MARKSMAN_TROUSERS, Fit::Feminine, "outfits/koenig_schuetze_trousers_f"},
    {IT_ROYAL_MARKSMAN_BOOTS, Fit::Masculine, "outfits/koenig_schuetze_boots_m"},
    {IT_ROYAL_MARKSMAN_BOOTS, Fit::Feminine, "outfits/koenig_schuetze_boots_f"},
    {IT_ROYAL_MARKSMAN_PAULDRONS, Fit::Masculine, "outfits/koenig_schuetze_pauldrons_m"},
    {IT_ROYAL_MARKSMAN_PAULDRONS, Fit::Feminine, "outfits/koenig_schuetze_pauldrons_f"},
    {IT_ROYAL_BULWARK_COAT, Fit::Masculine, "outfits/koenig_bollwerk_coat_m"},
    {IT_ROYAL_BULWARK_COAT, Fit::Feminine, "outfits/koenig_bollwerk_coat_f"},
    {IT_ROYAL_BULWARK_TROUSERS, Fit::Masculine, "outfits/koenig_bollwerk_trousers_m"},
    {IT_ROYAL_BULWARK_TROUSERS, Fit::Feminine, "outfits/koenig_bollwerk_trousers_f"},
    {IT_ROYAL_BULWARK_BOOTS, Fit::Masculine, "outfits/koenig_bollwerk_boots_m"},
    {IT_ROYAL_BULWARK_BOOTS, Fit::Feminine, "outfits/koenig_bollwerk_boots_f"},
    {IT_ROYAL_BULWARK_PAULDRONS, Fit::Masculine, "outfits/koenig_bollwerk_pauldrons_m"},
    {IT_ROYAL_BULWARK_PAULDRONS, Fit::Feminine, "outfits/koenig_bollwerk_pauldrons_f"},
    {IT_ROYAL_MEDIC_COAT, Fit::Masculine, "outfits/koenig_feldscher_coat_m"},
    {IT_ROYAL_MEDIC_COAT, Fit::Feminine, "outfits/koenig_feldscher_coat_f"},
    {IT_ROYAL_MEDIC_TROUSERS, Fit::Masculine, "outfits/koenig_feldscher_trousers_m"},
    {IT_ROYAL_MEDIC_TROUSERS, Fit::Feminine, "outfits/koenig_feldscher_trousers_f"},
    {IT_ROYAL_MEDIC_BOOTS, Fit::Masculine, "outfits/koenig_feldscher_boots_m"},
    {IT_ROYAL_MEDIC_BOOTS, Fit::Feminine, "outfits/koenig_feldscher_boots_f"},
    {IT_ROYAL_MEDIC_PAULDRONS, Fit::Masculine, "outfits/koenig_feldscher_pauldrons_m"},
    {IT_ROYAL_MEDIC_PAULDRONS, Fit::Feminine, "outfits/koenig_feldscher_pauldrons_f"},
    {IT_ROYAL_SHADE_COAT, Fit::Masculine, "outfits/koenig_klinge_coat_m"},
    {IT_ROYAL_SHADE_COAT, Fit::Feminine, "outfits/koenig_klinge_coat_f"},
    {IT_ROYAL_SHADE_TROUSERS, Fit::Masculine, "outfits/koenig_klinge_trousers_m"},
    {IT_ROYAL_SHADE_TROUSERS, Fit::Feminine, "outfits/koenig_klinge_trousers_f"},
    {IT_ROYAL_SHADE_BOOTS, Fit::Masculine, "outfits/koenig_klinge_boots_m"},
    {IT_ROYAL_SHADE_BOOTS, Fit::Feminine, "outfits/koenig_klinge_boots_f"},
    {IT_ROYAL_SHADE_PAULDRONS, Fit::Masculine, "outfits/koenig_klinge_pauldrons_m"},
    {IT_ROYAL_SHADE_PAULDRONS, Fit::Feminine, "outfits/koenig_klinge_pauldrons_f"},
    {IT_NIGHT_MARKSMAN_COAT, Fit::Masculine, "outfits/nacht_schuetze_coat_m"},
    {IT_NIGHT_MARKSMAN_COAT, Fit::Feminine, "outfits/nacht_schuetze_coat_f"},
    {IT_NIGHT_MARKSMAN_TROUSERS, Fit::Masculine, "outfits/nacht_schuetze_trousers_m"},
    {IT_NIGHT_MARKSMAN_TROUSERS, Fit::Feminine, "outfits/nacht_schuetze_trousers_f"},
    {IT_NIGHT_MARKSMAN_BOOTS, Fit::Masculine, "outfits/nacht_schuetze_boots_m"},
    {IT_NIGHT_MARKSMAN_BOOTS, Fit::Feminine, "outfits/nacht_schuetze_boots_f"},
    {IT_NIGHT_MARKSMAN_PAULDRONS, Fit::Masculine, "outfits/nacht_schuetze_pauldrons_m"},
    {IT_NIGHT_MARKSMAN_PAULDRONS, Fit::Feminine, "outfits/nacht_schuetze_pauldrons_f"},
    {IT_NIGHT_BULWARK_COAT, Fit::Masculine, "outfits/nacht_bollwerk_coat_m"},
    {IT_NIGHT_BULWARK_COAT, Fit::Feminine, "outfits/nacht_bollwerk_coat_f"},
    {IT_NIGHT_BULWARK_TROUSERS, Fit::Masculine, "outfits/nacht_bollwerk_trousers_m"},
    {IT_NIGHT_BULWARK_TROUSERS, Fit::Feminine, "outfits/nacht_bollwerk_trousers_f"},
    {IT_NIGHT_BULWARK_BOOTS, Fit::Masculine, "outfits/nacht_bollwerk_boots_m"},
    {IT_NIGHT_BULWARK_BOOTS, Fit::Feminine, "outfits/nacht_bollwerk_boots_f"},
    {IT_NIGHT_BULWARK_PAULDRONS, Fit::Masculine, "outfits/nacht_bollwerk_pauldrons_m"},
    {IT_NIGHT_BULWARK_PAULDRONS, Fit::Feminine, "outfits/nacht_bollwerk_pauldrons_f"},
    {IT_NIGHT_MEDIC_COAT, Fit::Masculine, "outfits/nacht_feldscher_coat_m"},
    {IT_NIGHT_MEDIC_COAT, Fit::Feminine, "outfits/nacht_feldscher_coat_f"},
    {IT_NIGHT_MEDIC_TROUSERS, Fit::Masculine, "outfits/nacht_feldscher_trousers_m"},
    {IT_NIGHT_MEDIC_TROUSERS, Fit::Feminine, "outfits/nacht_feldscher_trousers_f"},
    {IT_NIGHT_MEDIC_BOOTS, Fit::Masculine, "outfits/nacht_feldscher_boots_m"},
    {IT_NIGHT_MEDIC_BOOTS, Fit::Feminine, "outfits/nacht_feldscher_boots_f"},
    {IT_NIGHT_MEDIC_PAULDRONS, Fit::Masculine, "outfits/nacht_feldscher_pauldrons_m"},
    {IT_NIGHT_MEDIC_PAULDRONS, Fit::Feminine, "outfits/nacht_feldscher_pauldrons_f"},
    {IT_NIGHT_SHADE_COAT, Fit::Masculine, "outfits/nacht_klinge_coat_m"},
    {IT_NIGHT_SHADE_COAT, Fit::Feminine, "outfits/nacht_klinge_coat_f"},
    {IT_NIGHT_SHADE_TROUSERS, Fit::Masculine, "outfits/nacht_klinge_trousers_m"},
    {IT_NIGHT_SHADE_TROUSERS, Fit::Feminine, "outfits/nacht_klinge_trousers_f"},
    {IT_NIGHT_SHADE_BOOTS, Fit::Masculine, "outfits/nacht_klinge_boots_m"},
    {IT_NIGHT_SHADE_BOOTS, Fit::Feminine, "outfits/nacht_klinge_boots_f"},
    {IT_NIGHT_SHADE_PAULDRONS, Fit::Masculine, "outfits/nacht_klinge_pauldrons_m"},
    {IT_NIGHT_SHADE_PAULDRONS, Fit::Feminine, "outfits/nacht_klinge_pauldrons_f"},
    {IT_SICKLE_COAT, Fit::Masculine, "outfits/set_ronin_coat_m"},
    {IT_SICKLE_COAT, Fit::Feminine, "outfits/set_ronin_coat_f"},
    {IT_SICKLE_TROUSERS, Fit::Masculine, "outfits/set_ronin_trousers_m"},
    {IT_SICKLE_TROUSERS, Fit::Feminine, "outfits/set_ronin_trousers_f"},
    {IT_SICKLE_BOOTS, Fit::Masculine, "outfits/set_ronin_boots_m"},
    {IT_SICKLE_BOOTS, Fit::Feminine, "outfits/set_ronin_boots_f"},
    {IT_SICKLE_PAULDRONS, Fit::Masculine, "outfits/set_ronin_pauldrons_m"},
    {IT_SICKLE_PAULDRONS, Fit::Feminine, "outfits/set_ronin_pauldrons_f"},
    {IT_RUBY_MARKSMAN_COAT, Fit::Masculine, "outfits/rubin_schuetze_coat_m"},
    {IT_RUBY_MARKSMAN_COAT, Fit::Feminine, "outfits/rubin_schuetze_coat_f"},
    {IT_RUBY_MARKSMAN_TROUSERS, Fit::Masculine, "outfits/rubin_trousers_m"},
    {IT_RUBY_MARKSMAN_TROUSERS, Fit::Feminine, "outfits/rubin_trousers_f"},
    {IT_RUBY_MARKSMAN_BOOTS, Fit::Masculine, "outfits/rubin_boots_m"},
    {IT_RUBY_MARKSMAN_BOOTS, Fit::Feminine, "outfits/rubin_boots_f"},
    {IT_RUBY_MARKSMAN_PAULDRONS, Fit::Masculine, "outfits/rubin_schuetze_pauldrons_m"},
    {IT_RUBY_MARKSMAN_PAULDRONS, Fit::Feminine, "outfits/rubin_schuetze_pauldrons_f"},
    {IT_RUBY_BULWARK_COAT, Fit::Masculine, "outfits/rubin_bollwerk_coat_m"},
    {IT_RUBY_BULWARK_COAT, Fit::Feminine, "outfits/rubin_bollwerk_coat_f"},
    {IT_RUBY_BULWARK_TROUSERS, Fit::Masculine, "outfits/rubin_trousers_m"},
    {IT_RUBY_BULWARK_TROUSERS, Fit::Feminine, "outfits/rubin_trousers_f"},
    {IT_RUBY_BULWARK_BOOTS, Fit::Masculine, "outfits/rubin_boots_m"},
    {IT_RUBY_BULWARK_BOOTS, Fit::Feminine, "outfits/rubin_boots_f"},
    {IT_RUBY_BULWARK_PAULDRONS, Fit::Masculine, "outfits/rubin_bollwerk_pauldrons_m"},
    {IT_RUBY_BULWARK_PAULDRONS, Fit::Feminine, "outfits/rubin_bollwerk_pauldrons_f"},
    {IT_RUBY_MEDIC_COAT, Fit::Masculine, "outfits/rubin_feldscher_coat_m"},
    {IT_RUBY_MEDIC_COAT, Fit::Feminine, "outfits/rubin_feldscher_coat_f"},
    {IT_RUBY_MEDIC_TROUSERS, Fit::Masculine, "outfits/rubin_trousers_m"},
    {IT_RUBY_MEDIC_TROUSERS, Fit::Feminine, "outfits/rubin_trousers_f"},
    {IT_RUBY_MEDIC_BOOTS, Fit::Masculine, "outfits/rubin_boots_m"},
    {IT_RUBY_MEDIC_BOOTS, Fit::Feminine, "outfits/rubin_boots_f"},
    {IT_RUBY_MEDIC_PAULDRONS, Fit::Masculine, "outfits/rubin_feldscher_pauldrons_m"},
    {IT_RUBY_MEDIC_PAULDRONS, Fit::Feminine, "outfits/rubin_feldscher_pauldrons_f"},
    {IT_RUBY_SHADE_COAT, Fit::Masculine, "outfits/rubin_klinge_coat_m"},
    {IT_RUBY_SHADE_COAT, Fit::Feminine, "outfits/rubin_klinge_coat_f"},
    {IT_RUBY_SHADE_TROUSERS, Fit::Masculine, "outfits/rubin_trousers_m"},
    {IT_RUBY_SHADE_TROUSERS, Fit::Feminine, "outfits/rubin_trousers_f"},
    {IT_RUBY_SHADE_BOOTS, Fit::Masculine, "outfits/rubin_boots_m"},
    {IT_RUBY_SHADE_BOOTS, Fit::Feminine, "outfits/rubin_boots_f"},
    {IT_RUBY_SHADE_PAULDRONS, Fit::Masculine, "outfits/rubin_klinge_pauldrons_m"},
    {IT_RUBY_SHADE_PAULDRONS, Fit::Feminine, "outfits/rubin_klinge_pauldrons_f"},
    {IT_RUBY_RONIN_COAT, Fit::Masculine, "outfits/rubin_ronin_coat_m"},
    {IT_RUBY_RONIN_COAT, Fit::Feminine, "outfits/rubin_ronin_coat_f"},
    {IT_RUBY_RONIN_TROUSERS, Fit::Masculine, "outfits/rubin_trousers_m"},
    {IT_RUBY_RONIN_TROUSERS, Fit::Feminine, "outfits/rubin_trousers_f"},
    {IT_RUBY_RONIN_BOOTS, Fit::Masculine, "outfits/rubin_boots_m"},
    {IT_RUBY_RONIN_BOOTS, Fit::Feminine, "outfits/rubin_boots_f"},
    {IT_RUBY_RONIN_PAULDRONS, Fit::Masculine, "outfits/rubin_ronin_pauldrons_m"},
    {IT_RUBY_RONIN_PAULDRONS, Fit::Feminine, "outfits/rubin_ronin_pauldrons_f"},
    {IT_HEART_MARKSMAN_COAT, Fit::Masculine, "outfits/herz_schuetze_coat_m"},
    {IT_HEART_MARKSMAN_COAT, Fit::Feminine, "outfits/herz_schuetze_coat_f"},
    {IT_HEART_MARKSMAN_TROUSERS, Fit::Masculine, "outfits/herz_trousers_m"},
    {IT_HEART_MARKSMAN_TROUSERS, Fit::Feminine, "outfits/herz_trousers_f"},
    {IT_HEART_MARKSMAN_BOOTS, Fit::Masculine, "outfits/herz_boots_m"},
    {IT_HEART_MARKSMAN_BOOTS, Fit::Feminine, "outfits/herz_boots_f"},
    {IT_HEART_MARKSMAN_PAULDRONS, Fit::Masculine, "outfits/herz_schuetze_pauldrons_m"},
    {IT_HEART_MARKSMAN_PAULDRONS, Fit::Feminine, "outfits/herz_schuetze_pauldrons_f"},
    {IT_HEART_BULWARK_COAT, Fit::Masculine, "outfits/herz_bollwerk_coat_m"},
    {IT_HEART_BULWARK_COAT, Fit::Feminine, "outfits/herz_bollwerk_coat_f"},
    {IT_HEART_BULWARK_TROUSERS, Fit::Masculine, "outfits/herz_bollwerk_trousers_m"},
    {IT_HEART_BULWARK_TROUSERS, Fit::Feminine, "outfits/herz_bollwerk_trousers_f"},
    {IT_HEART_BULWARK_BOOTS, Fit::Masculine, "outfits/herz_boots_m"},
    {IT_HEART_BULWARK_BOOTS, Fit::Feminine, "outfits/herz_boots_f"},
    {IT_HEART_BULWARK_PAULDRONS, Fit::Masculine, "outfits/herz_bollwerk_pauldrons_m"},
    {IT_HEART_BULWARK_PAULDRONS, Fit::Feminine, "outfits/herz_bollwerk_pauldrons_f"},
    {IT_HEART_MEDIC_COAT, Fit::Masculine, "outfits/herz_feldscher_coat_m"},
    {IT_HEART_MEDIC_COAT, Fit::Feminine, "outfits/herz_feldscher_coat_f"},
    {IT_HEART_MEDIC_TROUSERS, Fit::Masculine, "outfits/herz_trousers_m"},
    {IT_HEART_MEDIC_TROUSERS, Fit::Feminine, "outfits/herz_trousers_f"},
    {IT_HEART_MEDIC_BOOTS, Fit::Masculine, "outfits/herz_boots_m"},
    {IT_HEART_MEDIC_BOOTS, Fit::Feminine, "outfits/herz_boots_f"},
    {IT_HEART_MEDIC_PAULDRONS, Fit::Masculine, "outfits/herz_feldscher_pauldrons_m"},
    {IT_HEART_MEDIC_PAULDRONS, Fit::Feminine, "outfits/herz_feldscher_pauldrons_f"},
    {IT_HEART_SHADE_COAT, Fit::Masculine, "outfits/herz_klinge_coat_m"},
    {IT_HEART_SHADE_COAT, Fit::Feminine, "outfits/herz_klinge_coat_f"},
    {IT_HEART_SHADE_TROUSERS, Fit::Masculine, "outfits/herz_trousers_m"},
    {IT_HEART_SHADE_TROUSERS, Fit::Feminine, "outfits/herz_trousers_f"},
    {IT_HEART_SHADE_BOOTS, Fit::Masculine, "outfits/herz_boots_m"},
    {IT_HEART_SHADE_BOOTS, Fit::Feminine, "outfits/herz_boots_f"},
    {IT_HEART_SHADE_PAULDRONS, Fit::Masculine, "outfits/herz_klinge_pauldrons_m"},
    {IT_HEART_SHADE_PAULDRONS, Fit::Feminine, "outfits/herz_klinge_pauldrons_f"},
    {IT_HEART_RONIN_COAT, Fit::Masculine, "outfits/herz_ronin_coat_m"},
    {IT_HEART_RONIN_COAT, Fit::Feminine, "outfits/herz_ronin_coat_f"},
    {IT_HEART_RONIN_TROUSERS, Fit::Masculine, "outfits/herz_ronin_trousers_m"},
    {IT_HEART_RONIN_TROUSERS, Fit::Feminine, "outfits/herz_ronin_trousers_f"},
    {IT_HEART_RONIN_BOOTS, Fit::Masculine, "outfits/herz_boots_m"},
    {IT_HEART_RONIN_BOOTS, Fit::Feminine, "outfits/herz_boots_f"},
    {IT_HEART_RONIN_PAULDRONS, Fit::Masculine, "outfits/herz_ronin_pauldrons_m"},
    {IT_HEART_RONIN_PAULDRONS, Fit::Feminine, "outfits/herz_ronin_pauldrons_f"},
};

bool fits(Fit fit, bool feminine) { return fit == Fit::Any || (fit == Fit::Feminine) == feminine; }

bool readBind(mm::ByteReader& r, uint32_t bodyVertices, GarmentBind& b) {
    b.lift = r.get<float>();
    const float sx = r.get<float>(), sy = r.get<float>(), sz = r.get<float>();
    b.slide = {sx, sy, sz};
    b.anchorBone = r.get<uint8_t>();
    b.anchorShare = r.get<uint8_t>();
    r.get<uint16_t>();
    float total = 0;
    for (int k = 0; k < GARMENT_SKIN_VERTICES; ++k) {
        b.vertex[size_t(k)] = r.get<uint32_t>();
        b.weight[size_t(k)] = r.get<float>();
        if (b.vertex[size_t(k)] >= bodyVertices || !(b.weight[size_t(k)] >= 0.0f)) return false;
        total += b.weight[size_t(k)];
    }
    if (!r.good() || !(total > 1e-6f) || !std::isfinite(b.lift) || !std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(sz)) return false;
    for (float& w : b.weight) w /= total;
    return true;
}

std::optional<GarmentAsset> loadGarment(const std::string& name) {
    const std::string modelPath = name + ".mmm";
    const std::optional<ModelAsset>& model = cachedModelAsset(modelPath);
    if (!model) return std::nullopt;
    std::vector<uint8_t> binding = mm::readFileBytes(modelAssetDir() + "/" + name + ".mmb");
    if (binding.empty()) return std::nullopt;
    return parseGarmentAsset(*model, std::move(binding));
}

struct BodySample {
    std::vector<Vec3> position, normal;
};

BodySample sampleBody(const MeshData& skin) {
    BodySample s;
    s.position.reserve(skin.vertices.size());
    s.normal.reserve(skin.vertices.size());
    for (const MeshVertex& v : skin.vertices) {
        s.position.push_back({v.px, v.py, v.pz});
        s.normal.push_back(mm::unpackPackedVec3(v.normal));
    }
    return s;
}

struct FittedVertex {
    Vec3 position, surface;
    SkinInfluence skin;
};

SkinInfluence blendSkin(const GarmentBind& b, const MeshData& skin) {
    std::array<float, 256> share{};
    std::array<uint8_t, 4 * GARMENT_SKIN_VERTICES + 1> used{};
    size_t usedCount = 0;
    auto give = [&](uint8_t bone, float amount) {
        if (amount <= 0.0f) return;
        if (share[bone] == 0.0f) used[usedCount++] = bone;
        share[bone] += amount;
    };
    const float anchor = float(b.anchorShare) / 255.0f;
    for (int k = 0; k < GARMENT_SKIN_VERTICES; ++k) {
        const SkinInfluence& s = skin.skin[b.vertex[size_t(k)]];
        for (int j = 0; j < 4; ++j) give(s.bone[j], (1.0f - anchor) * b.weight[size_t(k)] * float(s.weight[j]) / 255.0f);
    }
    give(b.anchorBone, anchor);
    const std::span<uint8_t> usedBones(used.data(), usedCount);
    std::sort(usedBones.begin(), usedBones.end(), [&](uint8_t x, uint8_t y) {
        const float sx = share[x], sy = share[y];
        return sx != sy ? sx > sy : x < y;
    });
    SkinInfluence out;
    float kept = 0;
    const size_t n = std::min<size_t>(usedCount, 4);
    for (size_t j = 0; j < n; ++j) kept += share[used[j]];
    int given = 0;
    for (size_t j = 0; j < n; ++j) {
        out.bone[j] = used[j];
        out.weight[j] = uint8_t(std::lround(255.0f * share[used[j]] / std::max(kept, 1e-6f)));
        given += out.weight[j];
    }
    out.weight[0] = uint8_t(std::clamp(int(out.weight[0]) + 255 - given, 0, 255));
    return out;
}

FittedVertex fitVertex(const GarmentBind& b, const BodySample& body, const MeshData& skin) {
    Vec3 surface{0, 0, 0}, normal{0, 0, 0};
    for (int k = 0; k < GARMENT_SKIN_VERTICES; ++k) {
        surface += body.position[b.vertex[size_t(k)]] * b.weight[size_t(k)];
        normal += body.normal[b.vertex[size_t(k)]] * b.weight[size_t(k)];
    }
    const Vec3 n = length(normal) > 1e-6f ? normalize(normal) : Vec3{0, 0, 1};
    return {surface + n * b.lift + b.slide, surface, blendSkin(b, skin)};
}

MeshData creasedMesh(const mm::hs::Soup& soup, const std::vector<FittedVertex>& fitted, uint8_t pieceTag) {
    MeshData m;
    const size_t triangles = soup.idx.size() / 3;
    std::vector<Vec3> faceNormal(triangles);
    std::vector<std::vector<uint32_t>> around(fitted.size());
    std::vector<Vec3> neighborSum(fitted.size(), Vec3{0, 0, 0});
    std::vector<float> neighborEdgeLen(fitted.size(), 0.0f);
    std::vector<uint32_t> neighborCount(fitted.size(), 0);
    for (size_t t = 0; t < triangles; ++t) {
        const uint32_t i0 = soup.idx[t * 3], i1 = soup.idx[t * 3 + 1], i2 = soup.idx[t * 3 + 2];
        const Vec3 a = fitted[i0].position, b = fitted[i1].position, c = fitted[i2].position;
        faceNormal[t] = cross(b - a, c - a);
        for (int k = 0; k < 3; ++k) around[soup.idx[t * 3 + size_t(k)]].push_back(uint32_t(t));
        const uint32_t tri[3] = {i0, i1, i2};
        for (int k = 0; k < 3; ++k) {
            const uint32_t u = tri[k], w = tri[(k + 1) % 3];
            const Vec3 d = fitted[w].position - fitted[u].position;
            const float el = length(d);
            neighborSum[u] += d, neighborEdgeLen[u] += el, ++neighborCount[u];
            neighborSum[w] -= d, neighborEdgeLen[w] += el, ++neighborCount[w];
        }
    }
    const float cosCrease = std::cos(GARMENT_CREASE_DEGREES * mm::PI / 180.0f);
    std::map<std::tuple<uint32_t, int, int, int>, uint32_t> made;
    m.indices.reserve(soup.idx.size());
    for (size_t t = 0; t < triangles; ++t) {
        if (length(faceNormal[t]) < 1e-14f) continue;
        const Vec3 nf = normalize(faceNormal[t]);
        for (int k = 0; k < 3; ++k) {
            const uint32_t corner = soup.idx[t * 3 + size_t(k)];
            Vec3 n{0, 0, 0};
            for (uint32_t g : around[corner])
                if (length(faceNormal[g]) > 1e-14f && dot(normalize(faceNormal[g]), nf) >= cosCrease) n += faceNormal[g];
            n = length(n) > 1e-14f ? normalize(n) : nf;
            const auto q = [](float v) { return int(std::lround(v * 511.0f)); };
            const auto key = std::make_tuple(corner, q(n.x), q(n.y), q(n.z));
            const auto it = made.find(key);
            if (it != made.end()) {
                m.indices.push_back(it->second);
                continue;
            }
            const FittedVertex& f = fitted[corner];
            const bool lining = dot(n, f.position - f.surface) < 0.0f;
            float cavity = 0.0f;
            float convex = 0.0f;
            if (neighborCount[corner] > 0 && neighborEdgeLen[corner] > 1e-6f) {
                const float meanEdge = neighborEdgeLen[corner] / float(neighborCount[corner]);
                const Vec3 meanDelta = neighborSum[corner] / float(neighborCount[corner]);
                const float signedCurv = dot(meanDelta, n) / std::max(meanEdge, 1e-4f);
                cavity = std::clamp(signedCurv * 1.55f, 0.0f, 1.0f);
                convex = std::clamp(-signedCurv * 1.65f, 0.0f, 1.0f);
            }
            const float verticalGround = 0.84f + 0.16f * std::clamp((f.position.y - 0.15f) / 1.25f, 0.0f, 1.0f);
            const float ao = (lining ? LINING_AO : (1.0f - 0.46f * cavity)) * verticalGround;
            const uint32_t v = m.vertex(f.position, n, 0, 0, 0, 0, convex, std::clamp(ao, 0.22f, 1.0f));
            m.vertices[v].g = pieceTag;
            m.skin.push_back(f.skin);
            made.emplace(key, v);
            m.indices.push_back(v);
        }
    }
    return m;
}

}  // namespace

std::optional<GarmentAsset> parseGarmentAsset(ModelAsset model, std::vector<uint8_t> binding) {
    mm::ByteReader r(std::move(binding));
    if (!r.magic("MMGB") || r.get<uint32_t>() != GARMENT_BINDING_VERSION) return std::nullopt;
    GarmentAsset g;
    g.bodyVertices = r.get<uint32_t>();
    const uint32_t parts = r.get<uint32_t>(), lods = r.get<uint32_t>();
    if (!r.good() || g.bodyVertices == 0 || g.bodyVertices > MAX_BODY_VERTICES || parts != model.parts.size() || lods != uint32_t(model.lodCount))
        return std::nullopt;
    g.bindsPerPartAndLod.resize(parts);
    for (size_t p = 0; p < parts; ++p) {
        g.bindsPerPartAndLod[p].resize(lods);
        for (size_t lod = 0; lod < lods; ++lod) {
            const uint32_t count = r.get<uint32_t>();
            if (!r.good() || count != model.parts[p].lods[lod].p.size()) return std::nullopt;
            std::vector<GarmentBind>& binds = g.bindsPerPartAndLod[p][lod];
            binds.resize(count);
            for (GarmentBind& b : binds)
                if (!readBind(r, g.bodyVertices, b)) return std::nullopt;
        }
    }
    if (r.left() != 0) return std::nullopt;
    g.model = std::move(model);
    return g;
}

const char* garmentAssetName(int item, bool feminine) {
    const char* any = nullptr;
    for (const GarmentEntry& e : GARMENTS) {
        if (e.item != item || !fits(e.fit, feminine)) continue;
        if (e.fit != Fit::Any) return e.name;
        any = e.name;
    }
    return any;
}

const GarmentAsset* cachedNamedGarment(const std::string& name) {
    static std::mutex lock;
    static std::map<std::string, std::optional<GarmentAsset>> cache;
    const std::lock_guard<std::mutex> guard(lock);
    auto [it, inserted] = cache.try_emplace(name);
    if (inserted) it->second = loadGarment(name);
    return it->second ? &*it->second : nullptr;
}

namespace {
const GarmentAsset* ifMadeFor(const HumanBody& body, const GarmentAsset* g) {
    if (!g || body.body.vertices.size() != g->bodyVertices || body.body.skin.size() != g->bodyVertices) return nullptr;
    return g;
}
}  // namespace

const GarmentAsset* cachedGarment(int item, bool feminine) {
    const char* name = garmentAssetName(item, feminine);
    return name ? cachedNamedGarment(name) : nullptr;
}

bool isModelledSetItem(int item) {
    return (item >= IT_MARKSMAN_COAT && item <= IT_NIGHT_SHADE_PAULDRONS) || (item >= IT_SICKLE_COAT && item <= IT_SICKLE_PAULDRONS) ||
           (item >= IT_RUBY_MARKSMAN_COAT && item <= IT_RUBY_RONIN_PAULDRONS) ||
           (item >= IT_HEART_MARKSMAN_COAT && item <= IT_HEART_RONIN_PAULDRONS);
}

const GarmentAsset* garmentFor(int item, bool feminine, const HumanBody& body) { return ifMadeFor(body, cachedGarment(item, feminine)); }

const GarmentAsset* garmentFor(const Appearance& look, EquipSlot slot, bool feminine, const HumanBody& body) {
    if (const std::optional<RelicLook> relic = relicIn(look, slot))
        if (const std::string name = relicGarmentName(*relic, slot, feminine); !name.empty())
            if (const GarmentAsset* g = ifMadeFor(body, cachedNamedGarment(name))) return g;
    return garmentFor(look.item(slot), feminine, body);
}

std::vector<std::pair<int, MeshData>> fitGarment(const GarmentAsset& garment, int lod, const HumanBody& body, const MaterialRoles& roles,
                                                 uint8_t pieceTag) {
    std::vector<std::pair<int, MeshData>> out;
    if (lod < 0 || lod >= garment.model.lodCount) return out;
    const BodySample sample = sampleBody(body.body);
    const size_t bones = body.skel.size();
    for (size_t p = 0; p < garment.model.parts.size(); ++p) {
        const mm::hs::Soup& soup = garment.model.parts[p].lods[size_t(lod)];
        if (soup.idx.empty()) continue;
        const std::vector<GarmentBind>& binds = garment.bindsPerPartAndLod[p][size_t(lod)];
        std::vector<FittedVertex> fitted;
        fitted.reserve(binds.size());
        for (GarmentBind b : binds) {
            if (b.anchorBone >= bones) b.anchorShare = 0;
            fitted.push_back(fitVertex(b, sample, body.body));
        }
        out.emplace_back(resolveSlot(garment.model.parts[p].slot, roles), creasedMesh(soup, fitted, pieceTag));
    }
    return out;
}

}  // namespace game
