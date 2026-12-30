#include "game/content/items.hpp"

#include <cmath>
#include <cstdio>

namespace game {

namespace {
constexpr uint8_t u8(int x) { return uint8_t(x); }
constexpr uint8_t H = HUMAN_BODIED, A = 1 << int(Species::Automaton), R = 1 << int(Species::Ratfolk);
constexpr uint8_t ALL = H | A | R, ANY_CLASS = 0xff;
constexpr uint8_t HEAVY = 1 << int(ClassId::Bollwerk);
constexpr uint8_t LIGHT = 1 << int(ClassId::Feldscher) | 1 << int(ClassId::Klinge);
constexpr uint8_t MEDIUM = 1 << int(ClassId::Schuetze) | 1 << int(ClassId::Ronin);

constexpr uint8_t P(Headwear p) { return uint8_t(p); }
constexpr uint8_t P(Shoulders p) { return uint8_t(p); }
constexpr uint8_t P(Torso p) { return uint8_t(p); }
constexpr uint8_t P(Legwear p) { return uint8_t(p); }
constexpr uint8_t P(Footwear p) { return uint8_t(p); }
constexpr uint8_t P(Back p) { return uint8_t(p); }
constexpr uint8_t P(Weapon p) { return uint8_t(p); }
constexpr uint8_t P(Offhand p) { return uint8_t(p); }

// Armour values stay small (a full heavy set ~45, i.e. hits x0.69); light clothing is 0-4 per piece.
/** Variant of a hand-modelled class set: above every variant bit of the sculpted pieces, so the look stays unique. */
constexpr uint32_t modelledSet(uint32_t number) { return number << 24; }

// clang-format off
constexpr ItemInfo ITEMS[ITEM_COUNT] = {
    {ITEM_NONE, EQ_HEAD, "NICHTS", 0, 0, CLOTH, -1, {}, ALL, ANY_CLASS},
    // ---- Kopf
    {IT_GOGGLES,   EQ_HEAD, "SCHUTZBRILLE",   P(Headwear::Goggles),    0, LEATHER, -1, {.armor = 1, .crit = 0.02f}, ALL, ANY_CLASS},
    {IT_TOP_HAT,   EQ_HEAD, "ZYLINDER",       P(Headwear::TopHat),     0, CLOTH,   -1, {.armor = 1, .maxStamina = 5}, ALL, ANY_CLASS},
    {IT_BOWLER,    EQ_HEAD, "MELONE",         P(Headwear::Bowler),     0, CLOTH,   -1, {.armor = 2}, ALL, ANY_CLASS},
    {IT_FLAT_CAP,  EQ_HEAD, "SCHIEBERMUETZE", P(Headwear::FlatCap),    0, CLOTH2,  -1, {.armor = 1, .moveSpeed = 1.01f}, ALL, ANY_CLASS},
    {IT_HOOD,      EQ_HEAD, "KAPUZE",         P(Headwear::Hood),       0, CLOTH,   -1, {.armor = 1, .crit = 0.02f}, ALL, ANY_CLASS},
    {IT_GAS_MASK,  EQ_HEAD, "GASMASKE",       P(Headwear::Respirator), 0, METAL,   -1, {.armor = 3, .staminaRegen = 1.05f}, ALL, ANY_CLASS},
    {IT_IRON_HELM, EQ_HEAD, "EISENHELM",      P(Headwear::IronHelm),   0, METAL,   -1, {.armor = 8, .moveSpeed = 0.99f}, ALL, ANY_CLASS},
    // ---- Schultern
    {IT_PAULDRON,  EQ_SHOULDERS, "SCHULTERPLATTE",  P(Shoulders::Pauldron),  0, METAL,  -1, {.armor = 4}, ALL, ANY_CLASS},
    {IT_PAULDRONS, EQ_SHOULDERS, "SCHULTERPLATTEN", P(Shoulders::Pauldrons), 0, METAL,  -1, {.armor = 8, .moveSpeed = 0.98f}, ALL, ANY_CLASS},
    {IT_MANTLE,    EQ_SHOULDERS, "UMHANG",          P(Shoulders::Mantle),    0, CLOTH2, -1, {.armor = 1, .maxStamina = 5}, ALL, ANY_CLASS},
    // ---- Oberteil
    {IT_SHIRT,      EQ_TOP, "HEMD",       P(Torso::Shirt),     0, CLOTH,   -1, {.armor = 1}, ALL, ANY_CLASS},
    {IT_WAISTCOAT,  EQ_TOP, "WESTE",      P(Torso::Waistcoat), 0, CLOTH,   -1, {.armor = 2, .crit = 0.01f}, ALL, ANY_CLASS},
    {IT_GREATCOAT,  EQ_TOP, "MANTEL",     P(Torso::Greatcoat), 0, CLOTH,   -1, {.armor = 5, .maxHp = 5}, ALL, ANY_CLASS},
    {IT_JACKET,     EQ_TOP, "LEDERJACKE", P(Torso::Jacket),    0, LEATHER, -1, {.armor = 5}, ALL, ANY_CLASS},
    {IT_APRON,      EQ_TOP, "SCHUERZE",   P(Torso::Apron),     0, CLOTH,   -1, {.armor = 3}, ALL, ANY_CLASS},
    {IT_PLATED,     EQ_TOP, "PANZERROCK", P(Torso::Plated),    TV_GAUNTLETS, METAL, -1, {.armor = 16, .maxHp = 10, .moveSpeed = 0.95f}, ALL, ANY_CLASS},
    {IT_ROBE,       EQ_TOP, "ROBE",       P(Torso::Robe),      0, CLOTH,   -1, {.armor = 1, .staminaRegen = 1.06f}, ALL, ANY_CLASS},
    {IT_RAGS,       EQ_TOP, "LUMPEN",     P(Torso::Rags),      0, CLOTH,   -1, {.moveSpeed = 1.01f}, ALL, ANY_CLASS},
    {IT_CORSET,     EQ_TOP, "KORSETT",    P(Torso::Corset),    0, CLOTH,   -1, {.armor = 2, .maxStamina = 5}, H | R, ANY_CLASS},
    {IT_WORK_APRON, EQ_TOP, "ARBEITSSCHUERZE", P(Torso::Apron), TV_GLOVES, CLOTH, -1, {.armor = 4}, ALL, ANY_CLASS},
    {IT_CORSET_GLOVES, EQ_TOP, "KORSETT MIT HANDSCHUHEN", P(Torso::Corset), TV_GLOVES, CLOTH, -1, {.armor = 3, .maxStamina = 5}, H | R, ANY_CLASS},
    {IT_STREET_JACKET, EQ_TOP, "STRASSENJACKE", P(Torso::Jacket), TV_SCARF, LEATHER, -1, {.armor = 5, .staminaRegen = 1.03f}, ALL, ANY_CLASS},
    {IT_WAISTCOAT_SCARF, EQ_TOP, "WESTE MIT SCHAL", P(Torso::Waistcoat), TV_SCARF, CLOTH, -1, {.armor = 2, .crit = 0.01f, .staminaRegen = 1.03f}, ALL, ANY_CLASS},
    {IT_JACKET_GAUNTLETS, EQ_TOP, "PANZERJACKE", P(Torso::Jacket), TV_GAUNTLETS, LEATHER, -1, {.armor = 10, .moveSpeed = 0.98f}, ALL, ANY_CLASS},
    // ---- Hose
    {IT_TROUSERS, EQ_TROUSERS, "HOSE",             P(Legwear::Trousers), 0, CLOTH2, -1, {.armor = 1}, ALL, ANY_CLASS},
    {IT_BREECHES, EQ_TROUSERS, "KNIEBUNDHOSE",     P(Legwear::Breeches), 0, CLOTH2, -1, {.armor = 1, .moveSpeed = 1.01f}, ALL, ANY_CLASS},
    {IT_SKIRT,    EQ_TROUSERS, "ROCK",             P(Legwear::Skirt),    0, CLOTH2, -1, {.armor = 1}, ALL, ANY_CLASS},
    {IT_LEGGINGS, EQ_TROUSERS, "LEGGINGS",         P(Legwear::Leggings), 0, CLOTH2, -1, {.moveSpeed = 1.02f}, H | R, ANY_CLASS},
    {IT_GREAVES,  EQ_TROUSERS, "BEINSCHIENENHOSE", P(Legwear::Greaves),  0, CLOTH2, -1, {.armor = 9, .moveSpeed = 0.97f}, ALL, ANY_CLASS},
    // ---- Schuhe
    {IT_BOOTS,      EQ_SHOES, "STIEFEL",         P(Footwear::Boots),     0, LEATHER, -1, {.armor = 1}, ALL, ANY_CLASS},
    {IT_WORK_BOOTS, EQ_SHOES, "ARBEITSSTIEFEL",  P(Footwear::WorkBoots), 0, LEATHER, -1, {.armor = 3}, ALL, ANY_CLASS},
    {IT_HIGH_BOOTS, EQ_SHOES, "OVERKNEESTIEFEL", P(Footwear::HighBoots), 0, LEATHER, -1, {.armor = 2, .moveSpeed = 1.01f}, H | R, ANY_CLASS},
    // ---- Rucksack
    {IT_BOILER,  EQ_BACKPACK, "DRUCKKESSEL", P(Back::Boiler),  0, METAL,   -1, {.armor = 2, .maxHp = 20, .capacity = 6}, ALL, ANY_CLASS},
    {IT_SATCHEL, EQ_BACKPACK, "TORNISTER",   P(Back::Satchel), 0, LEATHER, -1, {.maxStamina = 10}, ALL, ANY_CLASS},
    // ---- Waffe, Nebenhand
    {IT_SABRE,         EQ_WEAPON,  "SAEBEL",       P(Weapon::Sabre),        0, METAL,   -1, {.attackSpeed = 1.05f}, ALL, ANY_CLASS},
    {IT_CLEAVER,       EQ_WEAPON,  "HACKMESSER",   P(Weapon::Cleaver),      0, METAL,   -1, {.damage = 1.04f}, ALL, ANY_CLASS},
    {IT_HAMMER,        EQ_WEAPON,  "DAMPFHAMMER",  P(Weapon::Hammer),       0, METAL,   -1, {.damage = 1.12f, .attackSpeed = 0.9f}, ALL, ANY_CLASS},
    {IT_LANTERN_STAFF, EQ_WEAPON,  "LATERNENSTAB", P(Weapon::LanternStaff), 0, LEATHER, -1, {.staminaRegen = 1.08f}, ALL, ANY_CLASS},
    {IT_RIOT_SHIELD,   EQ_OFFHAND, "SCHUTZSCHILD", P(Offhand::RiotShield),  0, METAL,   -1, {.armor = 6, .moveSpeed = 0.98f}, ALL, ANY_CLASS},
    {IT_OFF_CLEAVER,   EQ_OFFHAND, "HACKMESSER",   P(Offhand::Cleaver),     0, METAL,   -1, {.damage = 1.03f}, ALL, ANY_CLASS},
    {IT_RIFLE,         EQ_WEAPON,  "DAMPFGEWEHR",  P(Weapon::Rifle),        0, METAL,   -1, {.damage = 1.06f, .attackSpeed = 0.95f}, ALL, ANY_CLASS},
    // ---- class looks (appended)
    {IT_DOME_HELM, EQ_HEAD, "KESSELHELM", P(Headwear::DomeHelm), 0, METAL,   -1, {.armor = 10, .moveSpeed = 0.99f}, ALL, HEAVY},
    {IT_WIDE_HAT,  EQ_HEAD, "SCHLAPPHUT", P(Headwear::WideHat),  0, LEATHER, -1, {.armor = 1, .crit = 0.03f}, H | R, MEDIUM},
    {IT_PLATED_HORN,    EQ_TOP, "PANZERROCK MIT SIGNALHORN", P(Torso::Plated), TV_GAUNTLETS | TV_HORN | TV_CAPE | TV_TASSETS, METAL, -1, {.armor = 16, .maxHp = 10, .moveSpeed = 0.95f}, ALL, HEAVY},
    {IT_FIELD_COAT,     EQ_TOP, "FELDSCHERMANTEL", P(Torso::FieldCoat), TV_GLOVES | TV_ARMBAND | TV_SASH | TV_MEDKIT | TV_STRAPS | TV_SHOULDER | TV_CUFFS, CLOTH, -1, {.armor = 5, .staminaRegen = 1.05f}, H | R, LIGHT},
    {IT_LEATHER_ARMOUR, EQ_TOP, "LEDERHARNISCH",   P(Torso::LeatherArmour), TV_GAUNTLETS | TV_BRACERS | TV_SCARF | TV_SASH | TV_STRAPS | TV_TASSETS | TV_CUIRASS, LEATHER, -1, {.armor = 8, .crit = 0.02f}, H | R, LIGHT},
    {IT_DUSTER,         EQ_TOP, "STAUBMANTEL",     P(Torso::Duster), TV_GLOVES | TV_HARNESS | TV_SHOULDER | TV_POCKETS | TV_CAPE, CLOTH, -1, {.armor = 5, .crit = 0.02f}, ALL, MEDIUM},
    {IT_LEATHER_TROUSERS, EQ_TROUSERS, "LEDERHOSE",      P(Legwear::Trousers), LV_LEATHER | LV_KNEES, LEATHER, -1, {.armor = 2}, ALL, u8(MEDIUM | LIGHT)},
    {IT_LEATHER_LEGGINGS, EQ_TROUSERS, "LEDERLEGGINGS",  P(Legwear::Leggings), LV_LEATHER | LV_KNEES | LV_THIGHS, LEATHER, -1, {.armor = 1, .moveSpeed = 1.02f}, H | R, LIGHT},
    {IT_TOWER_SHIELD, EQ_OFFHAND, "TURMSCHILD", P(Offhand::TowerShield), 0, METAL, -1, {.armor = 10, .moveSpeed = 0.96f}, ALL, HEAVY},
    {IT_BUCKLE_BOOTS, EQ_SHOES, "SCHNALLENSTIEFEL", P(Footwear::Boots),     FV_BUCKLES | FV_TOECAP, LEATHER, -1, {.armor = 3}, ALL, u8(MEDIUM | LIGHT)},
    {IT_SPLINT_BOOTS, EQ_SHOES, "SCHIENENSTIEFEL",  P(Footwear::Boots),     FV_BUCKLES | FV_SHIN | FV_TOECAP, LEATHER, -1, {.armor = 5, .moveSpeed = 0.99f}, H | R, LIGHT},
    {IT_PLATE_BOOTS,  EQ_SHOES, "PANZERSCHUHE",     P(Footwear::WorkBoots), FV_SABATON | FV_TOECAP, METAL, -1, {.armor = 6, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_SHORT_DUSTER,     EQ_TOP, "KURZER STAUBMANTEL", P(Torso::Duster), TV_GAUNTLETS | TV_BRACERS | TV_STUDS | TV_SHORT | TV_REVEALING, CLOTH, -1, {.armor = 5, .crit = 0.03f}, H | R, MEDIUM},
    {IT_PLATE_BUSTIER,    EQ_TOP, "PANZERMIEDER",       P(Torso::Plated), TV_GAUNTLETS | TV_HORN | TV_REVEALING | TV_TASSETS | TV_SHORT | TV_BACK_VENT, METAL, -1, {.armor = 13, .maxHp = 10, .moveSpeed = 0.97f}, H | R, HEAVY},
    {IT_SHORT_FIELD_COAT, EQ_TOP, "KURZER FELDSCHERMANTEL", P(Torso::FieldCoat), TV_GLOVES | TV_ARMBAND | TV_MEDKIT | TV_SHOULDER | TV_CUFFS | TV_SHORT | TV_BARE_MIDRIFF | TV_SLEEVELESS | TV_SASH, CLOTH, -1, {.armor = 4, .staminaRegen = 1.06f}, H | R, LIGHT},
    {IT_LEATHER_BUSTIER,  EQ_TOP, "LEDERMIEDER",        P(Torso::LeatherArmour), TV_GAUNTLETS | TV_BRACERS | TV_SCARF | TV_SASH | TV_TASSETS | TV_REVEALING | TV_PLUNGE, LEATHER, -1, {.armor = 6, .crit = 0.03f, .moveSpeed = 1.01f}, H | R, LIGHT},
    {IT_ASYM_PAULDRONS,   EQ_SHOULDERS, "EINSEITIGE SCHULTERPLATTEN", P(Shoulders::Pauldrons), SV_ASYMMETRIC, METAL, -1, {.armor = 6}, ALL, u8(LIGHT | HEAVY)},
    {IT_PLATED_THIGH_BOOTS, EQ_SHOES, "PANZER-OVERKNEES", P(Footwear::HighBoots), FV_BUCKLES | FV_SHIN | FV_TOECAP | FV_KNEE, LEATHER, -1, {.armor = 5, .moveSpeed = 1.0f}, H | R, ANY_CLASS},
    {IT_ARMOURED_DUSTER,  EQ_TOP, "BESCHLAGENER STAUBMANTEL", P(Torso::Duster), TV_GAUNTLETS | TV_BRACERS | TV_CROSS_HARNESS | TV_POCKETS | TV_STUDS | TV_BACK_VENT | TV_TABARD, CLOTH, -1, {.armor = 8, .crit = 0.02f}, ALL, MEDIUM},
    {IT_ROUNDED_PAULDRONS, EQ_SHOULDERS, "GERUNDETE SCHULTERPLATTEN", P(Shoulders::Pauldrons), SV_ROUNDED, METAL, -1, {.armor = 7, .moveSpeed = 0.99f}, ALL, LIGHT},
    {IT_GUNNER_HAT,        EQ_HEAD,      "SCHUETZENHUT",           P(Headwear::GunnerHat), 0, LEATHER, -1, {.armor = 2, .crit = 0.03f}, ALL, MEDIUM},
    {IT_MASKED_GUNNER_HAT, EQ_HEAD,      "SCHUETZENHUT MIT MASKE", P(Headwear::GunnerHat), HV_FACE_MASK, LEATHER, -1, {.armor = 2, .crit = 0.04f}, ALL, MEDIUM},
    {IT_CRESTED_PAULDRONS, EQ_SHOULDERS, "KAMMSCHULTERPLATTEN",    P(Shoulders::Pauldrons), SV_CRESTED, METAL, -1, {.armor = 7, .moveSpeed = 0.99f}, ALL, u8(MEDIUM | LIGHT)},
    {IT_GUNNER_JACKET,     EQ_TOP,       "SCHUETZENWAMS",          P(Torso::LeatherArmour), TV_GAUNTLETS | TV_BRACERS | TV_STRAPS | TV_CROSS_HARNESS | TV_TASSETS, LEATHER, -1, {.armor = 8, .crit = 0.02f}, ALL, MEDIUM},
    {IT_GUNNER_BODICE,     EQ_TOP,       "SCHUETZENMIEDER",        P(Torso::LeatherArmour), TV_GAUNTLETS | TV_BRACERS | TV_STRAPS | TV_CROSS_HARNESS | TV_TASSETS | TV_PLUNGE | TV_REVEALING | TV_SHORT, LEATHER, -1, {.armor = 7, .crit = 0.03f}, H | R, MEDIUM},
    {IT_PLATED_TROUSERS,   EQ_TROUSERS,  "BESCHLAGENE LEDERHOSE",  P(Legwear::Trousers), LV_LEATHER | LV_KNEES | LV_SHINS | LV_THIGHS, LEATHER, -1, {.armor = 4, .moveSpeed = 0.99f}, ALL, u8(MEDIUM | LIGHT)},
    {IT_GARTER_GREAVES,    EQ_TROUSERS,  "STRUMPFBANDPANZER",      P(Legwear::Leggings), LV_LEATHER | LV_KNEES | LV_SHINS | LV_GARTERS, LEATHER, -1, {.armor = 3, .moveSpeed = 1.01f}, H | R, u8(MEDIUM | LIGHT)},
    {IT_GUNNER_BOOTS,      EQ_SHOES,     "SCHUETZENSTIEFEL",       P(Footwear::Boots), FV_BUCKLES | FV_SHIN | FV_SABATON | FV_TOECAP, LEATHER, -1, {.armor = 5, .moveSpeed = 0.99f}, ALL, MEDIUM},
    {IT_QUIVER,            EQ_BACKPACK,  "KOECHER",                P(Back::Quiver), 0, LEATHER, -1, {.maxStamina = 5, .crit = 0.02f}, ALL, MEDIUM},
    {IT_ASSASSIN_HOOD,     EQ_HEAD,      "KLINGENKAPUZE",          P(Headwear::Hood), HV_FACE_MASK, CLOTH, -1, {.armor = 2, .crit = 0.04f, .moveSpeed = 1.01f}, ALL, LIGHT},
    {IT_VALKYRIE_CIRCLET,  EQ_HEAD,      "SCHILDMAID-DIADEM",      P(Headwear::Circlet), 0, METAL, -1, {.armor = 5, .maxHp = 8, .crit = 0.02f}, ALL, HEAVY},
    {IT_PLAGUE_MASK,       EQ_HEAD,      "FELDSCHER-SCHNABELMASKE", P(Headwear::PlagueMask), 0, LEATHER, -1, {.armor = 4, .staminaRegen = 1.08f}, H | R, LIGHT},
    {IT_JUGGERNAUT_HELM,   EQ_HEAD,      "MOLOCH-HELM",            P(Headwear::DomeHelm), HV_CRESTED, METAL, -1, {.armor = 12, .maxHp = 10, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_BLADE_PAULDRONS,   EQ_SHOULDERS, "KLINGENSCHULTERN",       P(Shoulders::Pauldrons), SV_ASYMMETRIC | SV_CRESTED, METAL, -1, {.armor = 6, .crit = 0.03f, .attackSpeed = 1.03f}, ALL, LIGHT},
    {IT_WINGED_PAULDRONS,  EQ_SHOULDERS, "FLUEGELSCHULTERN",       P(Shoulders::Pauldrons), SV_WINGED, METAL, -1, {.armor = 9, .maxHp = 10, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_VALKYRIE_PAULDRONS, EQ_SHOULDERS, "SCHILDMAID-SCHULTERN",  P(Shoulders::Pauldrons), SV_ASYMMETRIC | SV_WINGED, METAL, -1, {.armor = 8, .maxHp = 8}, ALL, HEAVY},
    {IT_AETHER_COILS,      EQ_SHOULDERS, "AETHER-SCHULTERSPULEN",  P(Shoulders::Coils), 0, METAL, -1, {.armor = 4, .maxStamina = 10, .staminaRegen = 1.08f}, ALL, LIGHT},
    {IT_OUTLAW_TRENCH,     EQ_TOP,       "BANDITENMANTEL",         P(Torso::Duster), TV_GAUNTLETS | TV_BRACERS | TV_HARNESS | TV_CAPE | TV_STUDS | TV_BACK_VENT | TV_POCKETS, CLOTH, -1, {.armor = 7, .crit = 0.03f}, ALL, MEDIUM},
    {IT_DREADNOUGHT_PLATE, EQ_TOP,       "DAMPFBRUSTPANZER",       P(Torso::Plated), TV_GAUNTLETS | TV_TASSETS | TV_CUIRASS | TV_HORN | TV_TABARD, METAL, -1, {.armor = 18, .maxHp = 15, .moveSpeed = 0.95f}, ALL, HEAVY},
    {IT_APOTHECARY_CORSET, EQ_TOP,       "APOTHEKER-MIEDER",       P(Torso::FieldCoat), TV_GLOVES | TV_ARMBAND | TV_MEDKIT | TV_CUFFS | TV_SASH | TV_SHORT | TV_BARE_MIDRIFF | TV_PLUNGE, CLOTH, -1, {.armor = 5, .staminaRegen = 1.08f}, H | R, LIGHT},
    {IT_SHADOW_HARNESS,    EQ_TOP,       "SCHATTENHARNISCH",       P(Torso::LeatherArmour), TV_GAUNTLETS | TV_BRACERS | TV_SCARF | TV_CROSS_HARNESS | TV_TASSETS | TV_REVEALING | TV_PLUNGE | TV_SHORT, LEATHER, -1, {.armor = 7, .crit = 0.04f, .moveSpeed = 1.02f}, H | R, LIGHT},
    {IT_VALKYRIE_CUISSES,  EQ_TROUSERS,  "SCHILDMAID-BEINSCHIENEN", P(Legwear::Leggings), LV_LEATHER | LV_KNEES | LV_SHINS | LV_GARTERS | LV_THIGHS, LEATHER, -1, {.armor = 5, .moveSpeed = 1.01f}, H | R, HEAVY},
    {IT_DREADNOUGHT_GREAVES, EQ_TROUSERS, "KAMPFBEINSCHIENEN",     P(Legwear::Greaves), LV_KNEES | LV_SHINS | LV_THIGHS, METAL, -1, {.armor = 11, .maxHp = 8, .moveSpeed = 0.96f}, ALL, HEAVY},
    {IT_PISTON_SABATONS,   EQ_SHOES,     "KOLBENSTIEFEL",          P(Footwear::WorkBoots), FV_BUCKLES | FV_SHIN | FV_SABATON | FV_TOECAP | FV_KNEE, METAL, -1, {.armor = 7, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_CORSAIR_BOOTS,     EQ_SHOES,     "KORSAREN-OVERKNEES",     P(Footwear::HighBoots), FV_BUCKLES | FV_SABATON | FV_TOECAP, LEATHER, -1, {.armor = 4, .moveSpeed = 1.02f}, H | R, LIGHT},
    {IT_AETHER_PACK,       EQ_BACKPACK,  "AETHER-TANK",            P(Back::AetherPack), 0, METAL, -1, {.armor = 2, .maxStamina = 12, .staminaRegen = 1.08f, .capacity = 4}, ALL, LIGHT},
    {IT_STEAM_THRUSTER,    EQ_BACKPACK,  "DAMPFDUESENPACK",        P(Back::Thruster), 0, METAL, -1, {.armor = 3, .moveSpeed = 1.04f, .capacity = 5}, ALL, LIGHT},
    {IT_MARKSMAN_COAT, EQ_TOP, "SCHARFSCHUETZENMANTEL", P(Torso::Jacket), modelledSet(1), CLOTH, -1, {.armor = 9, .crit = 0.03f}, ALL, MEDIUM},
    {IT_MARKSMAN_TROUSERS, EQ_TROUSERS, "SCHARFSCHUETZENHOSE", P(Legwear::Trousers), modelledSet(1), LEATHER, -1, {.armor = 4, .moveSpeed = 1.01f}, ALL, MEDIUM},
    {IT_MARKSMAN_BOOTS, EQ_SHOES, "SCHARFSCHUETZENSTIEFEL", P(Footwear::Boots), modelledSet(1), LEATHER, -1, {.armor = 5}, ALL, MEDIUM},
    {IT_MARKSMAN_PAULDRONS, EQ_SHOULDERS, "SCHARFSCHUETZENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(1), METAL, -1, {.armor = 7}, ALL, MEDIUM},
    {IT_BULWARK_COAT, EQ_TOP, "WALLPANZER", P(Torso::Jacket), modelledSet(2), METAL, -1, {.armor = 17, .maxHp = 12, .moveSpeed = 0.96f}, ALL, HEAVY},
    {IT_BULWARK_TROUSERS, EQ_TROUSERS, "WALLBEINSCHIENEN", P(Legwear::Trousers), modelledSet(2), METAL, -1, {.armor = 10, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_BULWARK_BOOTS, EQ_SHOES, "WALLSTIEFEL", P(Footwear::Boots), modelledSet(2), METAL, -1, {.armor = 7}, ALL, HEAVY},
    {IT_BULWARK_PAULDRONS, EQ_SHOULDERS, "WALLSCHULTERN", P(Shoulders::Pauldrons), modelledSet(2), METAL, -1, {.armor = 9, .maxHp = 8}, ALL, HEAVY},
    {IT_MEDIC_COAT, EQ_TOP, "WUNDARZTMANTEL", P(Torso::Jacket), modelledSet(3), CLOTH, -1, {.armor = 8, .staminaRegen = 1.06f}, ALL, LIGHT},
    {IT_MEDIC_TROUSERS, EQ_TROUSERS, "WUNDARZTHOSE", P(Legwear::Trousers), modelledSet(3), LEATHER, -1, {.armor = 4}, ALL, LIGHT},
    {IT_MEDIC_BOOTS, EQ_SHOES, "WUNDARZTSTIEFEL", P(Footwear::Boots), modelledSet(3), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_MEDIC_PAULDRONS, EQ_SHOULDERS, "WUNDARZTSCHULTERN", P(Shoulders::Pauldrons), modelledSet(3), METAL, -1, {.armor = 6, .maxStamina = 6}, ALL, LIGHT},
    {IT_SHADE_COAT, EQ_TOP, "SCHATTENWAMS", P(Torso::Jacket), modelledSet(4), LEATHER, -1, {.armor = 8, .crit = 0.04f}, ALL, LIGHT},
    {IT_SHADE_TROUSERS, EQ_TROUSERS, "SCHATTENHOSE", P(Legwear::Trousers), modelledSet(4), LEATHER, -1, {.armor = 4, .moveSpeed = 1.02f}, ALL, LIGHT},
    {IT_SHADE_BOOTS, EQ_SHOES, "SCHATTENSTIEFEL", P(Footwear::Boots), modelledSet(4), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_SHADE_PAULDRONS, EQ_SHOULDERS, "SCHATTENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(4), METAL, -1, {.armor = 6, .crit = 0.02f}, ALL, LIGHT},
    {IT_COPPER_MARKSMAN_COAT, EQ_TOP, "KUPFERSCHARFSCHUETZENMANTEL", P(Torso::Jacket), modelledSet(5), CLOTH, -1, {.armor = 9, .crit = 0.03f}, ALL, MEDIUM},
    {IT_COPPER_MARKSMAN_TROUSERS, EQ_TROUSERS, "KUPFERSCHARFSCHUETZENHOSE", P(Legwear::Trousers), modelledSet(5), LEATHER, -1, {.armor = 4, .moveSpeed = 1.01f}, ALL, MEDIUM},
    {IT_COPPER_MARKSMAN_BOOTS, EQ_SHOES, "KUPFERSCHARFSCHUETZENSTIEFEL", P(Footwear::Boots), modelledSet(5), LEATHER, -1, {.armor = 5}, ALL, MEDIUM},
    {IT_COPPER_MARKSMAN_PAULDRONS, EQ_SHOULDERS, "KUPFERSCHARFSCHUETZENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(5), METAL, -1, {.armor = 7}, ALL, MEDIUM},
    {IT_COPPER_BULWARK_COAT, EQ_TOP, "KUPFERWALLPANZER", P(Torso::Jacket), modelledSet(6), METAL, -1, {.armor = 17, .maxHp = 12, .moveSpeed = 0.96f}, ALL, HEAVY},
    {IT_COPPER_BULWARK_TROUSERS, EQ_TROUSERS, "KUPFERWALLBEINSCHIENEN", P(Legwear::Trousers), modelledSet(6), METAL, -1, {.armor = 10, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_COPPER_BULWARK_BOOTS, EQ_SHOES, "KUPFERWALLSTIEFEL", P(Footwear::Boots), modelledSet(6), METAL, -1, {.armor = 7}, ALL, HEAVY},
    {IT_COPPER_BULWARK_PAULDRONS, EQ_SHOULDERS, "KUPFERWALLSCHULTERN", P(Shoulders::Pauldrons), modelledSet(6), METAL, -1, {.armor = 9, .maxHp = 8}, ALL, HEAVY},
    {IT_COPPER_MEDIC_COAT, EQ_TOP, "KUPFERWUNDARZTMANTEL", P(Torso::Jacket), modelledSet(7), CLOTH, -1, {.armor = 8, .staminaRegen = 1.06f}, ALL, LIGHT},
    {IT_COPPER_MEDIC_TROUSERS, EQ_TROUSERS, "KUPFERWUNDARZTHOSE", P(Legwear::Trousers), modelledSet(7), LEATHER, -1, {.armor = 4}, ALL, LIGHT},
    {IT_COPPER_MEDIC_BOOTS, EQ_SHOES, "KUPFERWUNDARZTSTIEFEL", P(Footwear::Boots), modelledSet(7), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_COPPER_MEDIC_PAULDRONS, EQ_SHOULDERS, "KUPFERWUNDARZTSCHULTERN", P(Shoulders::Pauldrons), modelledSet(7), METAL, -1, {.armor = 6, .maxStamina = 6}, ALL, LIGHT},
    {IT_COPPER_SHADE_COAT, EQ_TOP, "KUPFERSCHATTENWAMS", P(Torso::Jacket), modelledSet(8), LEATHER, -1, {.armor = 8, .crit = 0.04f}, ALL, LIGHT},
    {IT_COPPER_SHADE_TROUSERS, EQ_TROUSERS, "KUPFERSCHATTENHOSE", P(Legwear::Trousers), modelledSet(8), LEATHER, -1, {.armor = 4, .moveSpeed = 1.02f}, ALL, LIGHT},
    {IT_COPPER_SHADE_BOOTS, EQ_SHOES, "KUPFERSCHATTENSTIEFEL", P(Footwear::Boots), modelledSet(8), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_COPPER_SHADE_PAULDRONS, EQ_SHOULDERS, "KUPFERSCHATTENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(8), METAL, -1, {.armor = 6, .crit = 0.02f}, ALL, LIGHT},
    {IT_ROYAL_MARKSMAN_COAT, EQ_TOP, "KOENIGSSCHARFSCHUETZENMANTEL", P(Torso::Jacket), modelledSet(9), CLOTH, -1, {.armor = 9, .crit = 0.03f}, ALL, MEDIUM},
    {IT_ROYAL_MARKSMAN_TROUSERS, EQ_TROUSERS, "KOENIGSSCHARFSCHUETZENHOSE", P(Legwear::Trousers), modelledSet(9), LEATHER, -1, {.armor = 4, .moveSpeed = 1.01f}, ALL, MEDIUM},
    {IT_ROYAL_MARKSMAN_BOOTS, EQ_SHOES, "KOENIGSSCHARFSCHUETZENSTIEFEL", P(Footwear::Boots), modelledSet(9), LEATHER, -1, {.armor = 5}, ALL, MEDIUM},
    {IT_ROYAL_MARKSMAN_PAULDRONS, EQ_SHOULDERS, "KOENIGSSCHARFSCHUETZENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(9), METAL, -1, {.armor = 7}, ALL, MEDIUM},
    {IT_ROYAL_BULWARK_COAT, EQ_TOP, "KOENIGSWALLPANZER", P(Torso::Jacket), modelledSet(10), METAL, -1, {.armor = 17, .maxHp = 12, .moveSpeed = 0.96f}, ALL, HEAVY},
    {IT_ROYAL_BULWARK_TROUSERS, EQ_TROUSERS, "KOENIGSWALLBEINSCHIENEN", P(Legwear::Trousers), modelledSet(10), METAL, -1, {.armor = 10, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_ROYAL_BULWARK_BOOTS, EQ_SHOES, "KOENIGSWALLSTIEFEL", P(Footwear::Boots), modelledSet(10), METAL, -1, {.armor = 7}, ALL, HEAVY},
    {IT_ROYAL_BULWARK_PAULDRONS, EQ_SHOULDERS, "KOENIGSWALLSCHULTERN", P(Shoulders::Pauldrons), modelledSet(10), METAL, -1, {.armor = 9, .maxHp = 8}, ALL, HEAVY},
    {IT_ROYAL_MEDIC_COAT, EQ_TOP, "KOENIGSWUNDARZTMANTEL", P(Torso::Jacket), modelledSet(11), CLOTH, -1, {.armor = 8, .staminaRegen = 1.06f}, ALL, LIGHT},
    {IT_ROYAL_MEDIC_TROUSERS, EQ_TROUSERS, "KOENIGSWUNDARZTHOSE", P(Legwear::Trousers), modelledSet(11), LEATHER, -1, {.armor = 4}, ALL, LIGHT},
    {IT_ROYAL_MEDIC_BOOTS, EQ_SHOES, "KOENIGSWUNDARZTSTIEFEL", P(Footwear::Boots), modelledSet(11), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_ROYAL_MEDIC_PAULDRONS, EQ_SHOULDERS, "KOENIGSWUNDARZTSCHULTERN", P(Shoulders::Pauldrons), modelledSet(11), METAL, -1, {.armor = 6, .maxStamina = 6}, ALL, LIGHT},
    {IT_ROYAL_SHADE_COAT, EQ_TOP, "KOENIGSSCHATTENWAMS", P(Torso::Jacket), modelledSet(12), LEATHER, -1, {.armor = 8, .crit = 0.04f}, ALL, LIGHT},
    {IT_ROYAL_SHADE_TROUSERS, EQ_TROUSERS, "KOENIGSSCHATTENHOSE", P(Legwear::Trousers), modelledSet(12), LEATHER, -1, {.armor = 4, .moveSpeed = 1.02f}, ALL, LIGHT},
    {IT_ROYAL_SHADE_BOOTS, EQ_SHOES, "KOENIGSSCHATTENSTIEFEL", P(Footwear::Boots), modelledSet(12), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_ROYAL_SHADE_PAULDRONS, EQ_SHOULDERS, "KOENIGSSCHATTENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(12), METAL, -1, {.armor = 6, .crit = 0.02f}, ALL, LIGHT},
    {IT_NIGHT_MARKSMAN_COAT, EQ_TOP, "NACHTSCHARFSCHUETZENMANTEL", P(Torso::Jacket), modelledSet(13), CLOTH, -1, {.armor = 9, .crit = 0.03f}, ALL, MEDIUM},
    {IT_NIGHT_MARKSMAN_TROUSERS, EQ_TROUSERS, "NACHTSCHARFSCHUETZENHOSE", P(Legwear::Trousers), modelledSet(13), LEATHER, -1, {.armor = 4, .moveSpeed = 1.01f}, ALL, MEDIUM},
    {IT_NIGHT_MARKSMAN_BOOTS, EQ_SHOES, "NACHTSCHARFSCHUETZENSTIEFEL", P(Footwear::Boots), modelledSet(13), LEATHER, -1, {.armor = 5}, ALL, MEDIUM},
    {IT_NIGHT_MARKSMAN_PAULDRONS, EQ_SHOULDERS, "NACHTSCHARFSCHUETZENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(13), METAL, -1, {.armor = 7}, ALL, MEDIUM},
    {IT_NIGHT_BULWARK_COAT, EQ_TOP, "NACHTWALLPANZER", P(Torso::Jacket), modelledSet(14), METAL, -1, {.armor = 17, .maxHp = 12, .moveSpeed = 0.96f}, ALL, HEAVY},
    {IT_NIGHT_BULWARK_TROUSERS, EQ_TROUSERS, "NACHTWALLBEINSCHIENEN", P(Legwear::Trousers), modelledSet(14), METAL, -1, {.armor = 10, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_NIGHT_BULWARK_BOOTS, EQ_SHOES, "NACHTWALLSTIEFEL", P(Footwear::Boots), modelledSet(14), METAL, -1, {.armor = 7}, ALL, HEAVY},
    {IT_NIGHT_BULWARK_PAULDRONS, EQ_SHOULDERS, "NACHTWALLSCHULTERN", P(Shoulders::Pauldrons), modelledSet(14), METAL, -1, {.armor = 9, .maxHp = 8}, ALL, HEAVY},
    {IT_NIGHT_MEDIC_COAT, EQ_TOP, "NACHTWUNDARZTMANTEL", P(Torso::Jacket), modelledSet(15), CLOTH, -1, {.armor = 8, .staminaRegen = 1.06f}, ALL, LIGHT},
    {IT_NIGHT_MEDIC_TROUSERS, EQ_TROUSERS, "NACHTWUNDARZTHOSE", P(Legwear::Trousers), modelledSet(15), LEATHER, -1, {.armor = 4}, ALL, LIGHT},
    {IT_NIGHT_MEDIC_BOOTS, EQ_SHOES, "NACHTWUNDARZTSTIEFEL", P(Footwear::Boots), modelledSet(15), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_NIGHT_MEDIC_PAULDRONS, EQ_SHOULDERS, "NACHTWUNDARZTSCHULTERN", P(Shoulders::Pauldrons), modelledSet(15), METAL, -1, {.armor = 6, .maxStamina = 6}, ALL, LIGHT},
    {IT_NIGHT_SHADE_COAT, EQ_TOP, "NACHTSCHATTENWAMS", P(Torso::Jacket), modelledSet(16), LEATHER, -1, {.armor = 8, .crit = 0.04f}, ALL, LIGHT},
    {IT_NIGHT_SHADE_TROUSERS, EQ_TROUSERS, "NACHTSCHATTENHOSE", P(Legwear::Trousers), modelledSet(16), LEATHER, -1, {.armor = 4, .moveSpeed = 1.02f}, ALL, LIGHT},
    {IT_NIGHT_SHADE_BOOTS, EQ_SHOES, "NACHTSCHATTENSTIEFEL", P(Footwear::Boots), modelledSet(16), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_NIGHT_SHADE_PAULDRONS, EQ_SHOULDERS, "NACHTSCHATTENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(16), METAL, -1, {.armor = 6, .crit = 0.02f}, ALL, LIGHT},
    {IT_GREAT_KATANA, EQ_WEAPON, "GROSSKATANA", P(Weapon::GreatKatana), 0, METAL, -1, {.damage = 1.1f, .attackSpeed = 0.95f}, ALL, ANY_CLASS},
    {IT_SICKLE_COAT, EQ_TOP, "SICHELKESSELPANZER", P(Torso::Jacket), modelledSet(17), METAL, -1, {.armor = 9, .crit = 0.03f}, ALL, MEDIUM},
    {IT_SICKLE_TROUSERS, EQ_TROUSERS, "SICHELKESSELHOSE", P(Legwear::Trousers), modelledSet(17), LEATHER, -1, {.armor = 4, .moveSpeed = 1.01f}, ALL, MEDIUM},
    {IT_SICKLE_BOOTS, EQ_SHOES, "SICHELKESSELSTIEFEL", P(Footwear::Boots), modelledSet(17), METAL, -1, {.armor = 5}, ALL, MEDIUM},
    {IT_SICKLE_PAULDRONS, EQ_SHOULDERS, "SICHELKESSELSCHULTERN", P(Shoulders::Pauldrons), modelledSet(17), METAL, -1, {.armor = 7}, ALL, MEDIUM},
    {IT_SICKLE_HELM, EQ_HEAD, "SICHELKESSELHELM", P(Headwear::IronHelm), HV_CRESCENT, METAL, -1, {.armor = 6}, ALL, MEDIUM},
    {IT_RUBY_MARKSMAN_COAT, EQ_TOP, "RUBINSCHARFSCHUETZENMANTEL", P(Torso::Jacket), modelledSet(18), CLOTH, -1, {.armor = 9, .crit = 0.03f}, ALL, MEDIUM},
    {IT_RUBY_MARKSMAN_TROUSERS, EQ_TROUSERS, "RUBINSCHARFSCHUETZENHOSE", P(Legwear::Trousers), modelledSet(18), LEATHER, -1, {.armor = 4, .moveSpeed = 1.01f}, ALL, MEDIUM},
    {IT_RUBY_MARKSMAN_BOOTS, EQ_SHOES, "RUBINSCHARFSCHUETZENSTIEFEL", P(Footwear::Boots), modelledSet(18), LEATHER, -1, {.armor = 5}, ALL, MEDIUM},
    {IT_RUBY_MARKSMAN_PAULDRONS, EQ_SHOULDERS, "RUBINSCHARFSCHUETZENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(18), METAL, -1, {.armor = 7}, ALL, MEDIUM},
    {IT_RUBY_BULWARK_COAT, EQ_TOP, "RUBINWALLPANZER", P(Torso::Jacket), modelledSet(19), METAL, -1, {.armor = 17, .maxHp = 12, .moveSpeed = 0.96f}, ALL, HEAVY},
    {IT_RUBY_BULWARK_TROUSERS, EQ_TROUSERS, "RUBINWALLBEINSCHIENEN", P(Legwear::Trousers), modelledSet(19), METAL, -1, {.armor = 10, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_RUBY_BULWARK_BOOTS, EQ_SHOES, "RUBINWALLSTIEFEL", P(Footwear::Boots), modelledSet(19), METAL, -1, {.armor = 7}, ALL, HEAVY},
    {IT_RUBY_BULWARK_PAULDRONS, EQ_SHOULDERS, "RUBINWALLSCHULTERN", P(Shoulders::Pauldrons), modelledSet(19), METAL, -1, {.armor = 9, .maxHp = 8}, ALL, HEAVY},
    {IT_RUBY_MEDIC_COAT, EQ_TOP, "RUBINWUNDARZTMANTEL", P(Torso::Jacket), modelledSet(20), CLOTH, -1, {.armor = 8, .staminaRegen = 1.06f}, ALL, LIGHT},
    {IT_RUBY_MEDIC_TROUSERS, EQ_TROUSERS, "RUBINWUNDARZTHOSE", P(Legwear::Trousers), modelledSet(20), LEATHER, -1, {.armor = 4}, ALL, LIGHT},
    {IT_RUBY_MEDIC_BOOTS, EQ_SHOES, "RUBINWUNDARZTSTIEFEL", P(Footwear::Boots), modelledSet(20), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_RUBY_MEDIC_PAULDRONS, EQ_SHOULDERS, "RUBINWUNDARZTSCHULTERN", P(Shoulders::Pauldrons), modelledSet(20), METAL, -1, {.armor = 6, .maxStamina = 6}, ALL, LIGHT},
    {IT_RUBY_SHADE_COAT, EQ_TOP, "RUBINSCHATTENWAMS", P(Torso::Jacket), modelledSet(21), LEATHER, -1, {.armor = 8, .crit = 0.04f}, ALL, LIGHT},
    {IT_RUBY_SHADE_TROUSERS, EQ_TROUSERS, "RUBINSCHATTENHOSE", P(Legwear::Trousers), modelledSet(21), LEATHER, -1, {.armor = 4, .moveSpeed = 1.02f}, ALL, LIGHT},
    {IT_RUBY_SHADE_BOOTS, EQ_SHOES, "RUBINSCHATTENSTIEFEL", P(Footwear::Boots), modelledSet(21), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_RUBY_SHADE_PAULDRONS, EQ_SHOULDERS, "RUBINSCHATTENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(21), METAL, -1, {.armor = 6, .crit = 0.02f}, ALL, LIGHT},
    {IT_RUBY_RONIN_COAT, EQ_TOP, "RUBINRONINMANTEL", P(Torso::Jacket), modelledSet(22), CLOTH, -1, {.armor = 9, .crit = 0.03f}, ALL, MEDIUM},
    {IT_RUBY_RONIN_TROUSERS, EQ_TROUSERS, "RUBINRONINHOSE", P(Legwear::Trousers), modelledSet(22), LEATHER, -1, {.armor = 4, .moveSpeed = 1.01f}, ALL, MEDIUM},
    {IT_RUBY_RONIN_BOOTS, EQ_SHOES, "RUBINRONINSTIEFEL", P(Footwear::Boots), modelledSet(22), LEATHER, -1, {.armor = 5}, ALL, MEDIUM},
    {IT_RUBY_RONIN_PAULDRONS, EQ_SHOULDERS, "RUBINRONINSCHULTERN", P(Shoulders::Pauldrons), modelledSet(22), METAL, -1, {.armor = 7}, ALL, MEDIUM},
    {IT_HALF_MASK, EQ_HEAD, "HALBMASKE", P(Headwear::HalfMask), HV_FACE_MASK, LEATHER, -1, {.armor = 2, .crit = 0.03f}, ALL, ANY_CLASS},
    {IT_HEART_MARKSMAN_COAT, EQ_TOP, "HERZBRECHERSCHARFSCHUETZENMANTEL", P(Torso::Jacket), modelledSet(23), CLOTH, -1, {.armor = 9, .crit = 0.03f}, ALL, MEDIUM},
    {IT_HEART_MARKSMAN_TROUSERS, EQ_TROUSERS, "HERZBRECHERSCHARFSCHUETZENHOSE", P(Legwear::Trousers), modelledSet(23), LEATHER, -1, {.armor = 4, .moveSpeed = 1.01f}, ALL, MEDIUM},
    {IT_HEART_MARKSMAN_BOOTS, EQ_SHOES, "HERZBRECHERSCHARFSCHUETZENSTIEFEL", P(Footwear::Boots), modelledSet(23), LEATHER, -1, {.armor = 5}, ALL, MEDIUM},
    {IT_HEART_MARKSMAN_PAULDRONS, EQ_SHOULDERS, "HERZBRECHERSCHARFSCHUETZENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(23), METAL, -1, {.armor = 7}, ALL, MEDIUM},
    {IT_HEART_BULWARK_COAT, EQ_TOP, "HERZBRECHERWALLPANZER", P(Torso::Jacket), modelledSet(24), METAL, -1, {.armor = 17, .maxHp = 12, .moveSpeed = 0.96f}, ALL, HEAVY},
    {IT_HEART_BULWARK_TROUSERS, EQ_TROUSERS, "HERZBRECHERWALLBEINSCHIENEN", P(Legwear::Trousers), modelledSet(24), METAL, -1, {.armor = 10, .moveSpeed = 0.98f}, ALL, HEAVY},
    {IT_HEART_BULWARK_BOOTS, EQ_SHOES, "HERZBRECHERWALLSTIEFEL", P(Footwear::Boots), modelledSet(24), METAL, -1, {.armor = 7}, ALL, HEAVY},
    {IT_HEART_BULWARK_PAULDRONS, EQ_SHOULDERS, "HERZBRECHERWALLSCHULTERN", P(Shoulders::Pauldrons), modelledSet(24), METAL, -1, {.armor = 9, .maxHp = 8}, ALL, HEAVY},
    {IT_HEART_MEDIC_COAT, EQ_TOP, "HERZBRECHERWUNDARZTMANTEL", P(Torso::Jacket), modelledSet(25), CLOTH, -1, {.armor = 8, .staminaRegen = 1.06f}, ALL, LIGHT},
    {IT_HEART_MEDIC_TROUSERS, EQ_TROUSERS, "HERZBRECHERWUNDARZTHOSE", P(Legwear::Trousers), modelledSet(25), LEATHER, -1, {.armor = 4}, ALL, LIGHT},
    {IT_HEART_MEDIC_BOOTS, EQ_SHOES, "HERZBRECHERWUNDARZTSTIEFEL", P(Footwear::Boots), modelledSet(25), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_HEART_MEDIC_PAULDRONS, EQ_SHOULDERS, "HERZBRECHERWUNDARZTSCHULTERN", P(Shoulders::Pauldrons), modelledSet(25), METAL, -1, {.armor = 6, .maxStamina = 6}, ALL, LIGHT},
    {IT_HEART_SHADE_COAT, EQ_TOP, "HERZBRECHERSCHATTENWAMS", P(Torso::Jacket), modelledSet(26), LEATHER, -1, {.armor = 8, .crit = 0.04f}, ALL, LIGHT},
    {IT_HEART_SHADE_TROUSERS, EQ_TROUSERS, "HERZBRECHERSCHATTENHOSE", P(Legwear::Trousers), modelledSet(26), LEATHER, -1, {.armor = 4, .moveSpeed = 1.02f}, ALL, LIGHT},
    {IT_HEART_SHADE_BOOTS, EQ_SHOES, "HERZBRECHERSCHATTENSTIEFEL", P(Footwear::Boots), modelledSet(26), LEATHER, -1, {.armor = 5}, ALL, LIGHT},
    {IT_HEART_SHADE_PAULDRONS, EQ_SHOULDERS, "HERZBRECHERSCHATTENSCHULTERN", P(Shoulders::Pauldrons), modelledSet(26), METAL, -1, {.armor = 6, .crit = 0.02f}, ALL, LIGHT},
    {IT_HEART_RONIN_COAT, EQ_TOP, "HERZBRECHERRONINMANTEL", P(Torso::Jacket), modelledSet(27), CLOTH, -1, {.armor = 9, .crit = 0.03f}, ALL, MEDIUM},
    {IT_HEART_RONIN_TROUSERS, EQ_TROUSERS, "HERZBRECHERRONINHOSE", P(Legwear::Trousers), modelledSet(27), LEATHER, -1, {.armor = 4, .moveSpeed = 1.01f}, ALL, MEDIUM},
    {IT_HEART_RONIN_BOOTS, EQ_SHOES, "HERZBRECHERRONINSTIEFEL", P(Footwear::Boots), modelledSet(27), LEATHER, -1, {.armor = 5}, ALL, MEDIUM},
    {IT_HEART_RONIN_PAULDRONS, EQ_SHOULDERS, "HERZBRECHERRONINSCHULTERN", P(Shoulders::Pauldrons), modelledSet(27), METAL, -1, {.armor = 7}, ALL, MEDIUM},
};
// clang-format on

int pct(float mul) { return int(std::lround((mul - 1.0f) * 100.0f)); }
}  // namespace

int itemCount() { return ITEM_COUNT; }

ColourSlot colourOf(int slot) {
    switch (slot) {
        case CLOTH2: return C_CLOTH2;
        case LEATHER: return C_LEATHER;
        case METAL: return C_METAL;
        case TRIM: return C_TRIM;
        default: return C_CLOTH;
    }
}

std::array<CharSlot, PIECE_COLOURS> pieceChannels(int item) {
    const int main = item > ITEM_NONE && item < ITEM_COUNT ? ITEMS[item].material : int(CLOTH);
    const CharSlot own = main == LEATHER || main == METAL || main == CLOTH2 ? CharSlot(main) : CLOTH;
    return {own, TRIM, own == CLOTH2 ? CLOTH : CLOTH2, own == LEATHER ? METAL : LEATHER};
}

const ItemInfo& itemInfo(int id) { return ITEMS[id >= 0 && id < ITEM_COUNT ? id : 0]; }

bool canEquip(Species sp, int id, EquipSlot s) {
    if (id == ITEM_NONE) return true;
    if (id < 0 || id >= ITEM_COUNT) return false;
    const ItemInfo& it = ITEMS[id];
    return it.slot == s && (it.species & (1 << int(sp)));
}

bool canEquipForClass(Species sp, ClassId cls, int id, EquipSlot s) {
    if (!canEquip(sp, id, s)) return false;
    if (id == ITEM_NONE) return true;
    return (ITEMS[id].classes & (1 << int(cls))) != 0;
}

std::vector<int> itemsForSlot(EquipSlot s, Species sp) {
    std::vector<int> out{ITEM_NONE};
    for (int id = 1; id < ITEM_COUNT; ++id)
        if (canEquip(sp, id, s)) out.push_back(id);
    return out;
}

std::vector<int> itemsForSlot(EquipSlot s, Species sp, ClassId cls) {
    std::vector<int> out{ITEM_NONE};
    for (int id = 1; id < ITEM_COUNT; ++id)
        if (canEquipForClass(sp, cls, id, s)) out.push_back(id);
    return out;
}

bool equip(Appearance& a, int id) {
    if (id <= ITEM_NONE || id >= ITEM_COUNT) return false;
    const ItemInfo& it = ITEMS[id];
    if (!canEquip(a.species, id, it.slot)) return false;
    a.equipment[it.slot] = uint8_t(id);
    if (it.tint >= 0) {
        const ColourSlot c = colourOf(it.material);
        a.colours[c] = uint8_t(std::min(int(it.tint), paletteSize(c, a.species) - 1));
    }
    return true;
}

std::string itemEffect(const ItemInfo& it) {
    std::string s;
    char buf[48];
    auto add = [&](const char* text) {
        if (!s.empty()) s += ", ";
        s += text;
    };
    const ItemStats& st = it.stats;
    if (st.armor) std::snprintf(buf, sizeof buf, "RUESTUNG %d", st.armor), add(buf);
    if (st.maxHp != 0) std::snprintf(buf, sizeof buf, "LEBEN %+d", int(st.maxHp)), add(buf);
    if (st.maxStamina != 0) std::snprintf(buf, sizeof buf, "AUSDAUER %+d", int(st.maxStamina)), add(buf);
    if (st.capacity) std::snprintf(buf, sizeof buf, "DRUCK %+d", st.capacity), add(buf);
    if (st.crit != 0) std::snprintf(buf, sizeof buf, "KRITISCH %+d %%", int(std::lround(st.crit * 100))), add(buf);
    if (pct(st.damage)) std::snprintf(buf, sizeof buf, "SCHADEN %+d %%", pct(st.damage)), add(buf);
    if (pct(st.attackSpeed)) std::snprintf(buf, sizeof buf, "ANGRIFFSTEMPO %+d %%", pct(st.attackSpeed)), add(buf);
    if (pct(st.moveSpeed)) std::snprintf(buf, sizeof buf, "TEMPO %+d %%", pct(st.moveSpeed)), add(buf);
    if (pct(st.staminaRegen)) std::snprintf(buf, sizeof buf, "AUSDAUER-REGENERATION %+d %%", pct(st.staminaRegen)), add(buf);
    return s;
}

ItemStats equipmentStats(const Appearance& a) {
    ItemStats sum;
    for (int s = 0; s < EQ_COUNT; ++s) {
        const ItemStats& st = equippedItem(a, EquipSlot(s)).stats;
        sum.armor += st.armor;
        sum.maxHp += st.maxHp;
        sum.maxStamina += st.maxStamina;
        sum.crit += st.crit;
        sum.capacity += st.capacity;
        sum.damage *= st.damage;
        sum.attackSpeed *= st.attackSpeed;
        sum.moveSpeed *= st.moveSpeed;
        sum.staminaRegen *= st.staminaRegen;
    }
    return sum;
}

int findItem(EquipSlot s, int piece, int variant) {
    if (piece == 0) return ITEM_NONE;
    for (int id = 1; id < ITEM_COUNT; ++id)
        if (ITEMS[id].slot == s && ITEMS[id].piece == piece && ITEMS[id].variant == uint32_t(variant)) return id;
    return -1;
}

}  // namespace game
