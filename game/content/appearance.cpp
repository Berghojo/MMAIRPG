#include "game/content/appearance.hpp"
#include "game/content/carved_head.hpp"
#include "game/content/civil_defs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

#include "engine/core/math.hpp"
#include "engine/core/rng.hpp"
#include "game/content/class_sets.hpp"
#include "game/content/relic_looks.hpp"
#include "game/content/items.hpp"
#include "game/content/materials.hpp"

namespace game {
using namespace mm;

namespace {
constexpr Vec3 TOOTH_IVORY{0.90f, 0.84f, 0.70f};
constexpr uint8_t H = HUMAN_BODIED, A = 1 << int(Species::Automaton), R = 1 << int(Species::Ratfolk);
constexpr uint8_t ALL = H | A | R;

constexpr SliderInfo SLIDERS[SL_COUNT] = {
    {"KOERPERGROESSE", G_BODY, ALL},  {"STATUR", G_BODY, ALL},        {"MUSKELN", G_BODY, ALL},       {"GEWICHT", G_BODY, ALL},
    {"SCHULTERN", G_BODY, ALL},       {"BRUST", G_BODY, ALL},           {"TAILLE", G_BODY, ALL},        {"HUEFTEN", G_BODY, ALL},
    {"ARME", G_BODY, ALL},            {"BEINE", G_BODY, ALL},           {"HALS", G_BODY, ALL},          {"KOPFGROESSE", G_BODY, ALL},
    {"GESICHTSBREITE", G_HEAD, ALL},  {"GESICHTSLAENGE", G_HEAD, ALL},  {"STIRN", G_HEAD, H | R},      {"KIEFER", G_HEAD, ALL},
    {"KINNLAENGE", G_HEAD, H | R},    {"KINNVORSPRUNG", G_HEAD, H},     {"WANGENKNOCHEN", G_HEAD, H | R}, {"WANGEN", G_HEAD, H | R},
    {"BRAUENHOEHE", G_HEAD, H | R},   {"BRAUENWULST", G_HEAD, ALL},
    {"AUGENGROESSE", G_EYES, ALL},    {"AUGENABSTAND", G_EYES, ALL},    {"AUGENHOEHE", G_EYES, ALL},    {"AUGENTIEFE", G_EYES, H | R},
    {"AUGENNEIGUNG", G_EYES, H | R},  {"LIDOEFFNUNG", G_EYES, H | R},
    {"NASENLAENGE", G_FEATURES, H},   {"NASENBREITE", G_FEATURES, H | R}, {"NASENRUECKEN", G_FEATURES, H}, {"NASENSPITZE", G_FEATURES, H},
    {"MUNDBREITE", G_FEATURES, H | R}, {"MUNDHOEHE", G_FEATURES, H},    {"OBERLIPPE", G_FEATURES, H},   {"UNTERLIPPE", G_FEATURES, H},
    {"OHRGROESSE", G_FEATURES, H | R}, {"SPITZE OHREN", G_FEATURES, H}, {"ALTER", G_FEATURES, H | R},
    {"SCHNAUZE", G_SPECIES, R},       {"SCHWANZ", G_SPECIES, R},        {"SCHNURRHAARE", G_SPECIES, R}, {"PANZERUNG", G_SPECIES, A},
    {"SCHORNSTEINE", G_SPECIES, A},
    {"AUGENBRAUEN", G_EYES, H | R},   {"WIMPERN", G_EYES, H | R},       {"PORZELLANMASKE", G_SPECIES, A},
    {"KIEFERLINIE", G_HEAD, H},       {"BRAUENVERLAUF", G_EYES, H},     {"OBERLIPPENHOEHE", G_FEATURES, H}, {"WANGENPARTIE", G_HEAD, H}, {"BRAUENWEICHE", G_EYES, H}, {"LIDSCHATTEN", G_EYES, H},
};

struct Swatch {
    float r, g, b;
};
constexpr Swatch SKIN_HUMAN[] = {{0.925f, 0.812f, 0.745f}, {0.878f, 0.742f, 0.658f}, {0.815f, 0.668f, 0.580f}, {0.742f, 0.592f, 0.504f},
                                 {0.665f, 0.515f, 0.432f}, {0.582f, 0.436f, 0.360f}, {0.492f, 0.348f, 0.282f}, {0.398f, 0.268f, 0.212f},
                                 {0.299f, 0.196f, 0.156f}, {0.218f, 0.144f, 0.118f}, {0.7f, 0.68f, 0.63f},     {0.55f, 0.58f, 0.55f}};
constexpr Swatch FUR[] = {{0.4f, 0.36f, 0.32f}, {0.13f, 0.12f, 0.11f}, {0.86f, 0.84f, 0.79f}, {0.66f, 0.55f, 0.4f}, {0.5f, 0.3f, 0.18f},
                          {0.36f, 0.38f, 0.4f}, {0.78f, 0.7f, 0.56f},  {0.25f, 0.18f, 0.13f}};
constexpr Swatch PLATING[] = {{0.74f, 0.58f, 0.40f}, {0.56f, 0.34f, 0.24f}, {0.2f, 0.2f, 0.21f},  {0.38f, 0.4f, 0.43f},
                              {0.62f, 0.63f, 0.65f}, {0.35f, 0.55f, 0.48f}, {0.5f, 0.12f, 0.1f}, {0.8f, 0.76f, 0.66f}};
constexpr Swatch SW_EYES[] = {{0.42f, 0.5f, 0.58f}, {0.24f, 0.4f, 0.62f}, {0.3f, 0.5f, 0.3f}, {0.45f, 0.4f, 0.22f}, {0.50f, 0.34f, 0.20f},
                           {0.16f, 0.1f, 0.07f}, {0.75f, 0.5f, 0.15f}, {0.45f, 0.3f, 0.6f}, {0.7f, 0.82f, 0.88f}, {0.65f, 0.12f, 0.1f}, {0.45f, 0.52f, 0.42f},
                           {0.52f, 0.72f, 0.86f}, {0.55f, 0.44f, 0.76f}, {0.36f, 0.60f, 0.45f}, {0.36f, 0.64f, 0.65f}, {0.78f, 0.60f, 0.32f}};
constexpr int SILVER_HAIR = 11, SILVER_METAL = 2, GREEN_GLOW = 2;
constexpr float HAIR_ROUGHNESS = 0.34f;
constexpr float BROW_SOFTNESS_TOWARDS_HAIR = 1.4f;
constexpr float HAIR_RELIEF_DEPTH = 0.8f;
constexpr float HAIR_RELIEF_TILE = 2.0f;
constexpr Swatch SW_HAIR[] = {{0.12f, 0.10f, 0.10f}, {0.16f, 0.1f, 0.07f}, {0.28f, 0.18f, 0.11f}, {0.38f, 0.22f, 0.12f}, {0.45f, 0.17f, 0.08f},
                           {0.6f, 0.25f, 0.1f},   {0.36f, 0.15f, 0.06f}, {0.55f, 0.42f, 0.25f}, {0.75f, 0.6f, 0.36f}, {0.88f, 0.84f, 0.72f},
                           {0.5f, 0.5f, 0.5f},    {0.86f, 0.87f, 0.9f},  {0.1f, 0.55f, 0.55f},  {0.45f, 0.2f, 0.65f},  {0.7f, 0.08f, 0.12f},
                           {0.62f, 0.3f, 0.14f},  {0.93f, 0.91f, 0.85f}, {0.66f, 0.6f, 0.5f},   {0.22f, 0.3f, 0.5f},   {0.25f, 0.4f, 0.18f},
                           {0.78f, 0.38f, 0.48f}, {0.27f, 0.205f, 0.185f}};
constexpr Swatch SW_CLOTH[] = {{0.09f, 0.09f, 0.10f}, {0.2f, 0.2f, 0.21f},   {0.3f, 0.34f, 0.38f}, {0.12f, 0.16f, 0.3f},
                            {0.2f, 0.18f, 0.42f},  {0.1f, 0.35f, 0.38f},  {0.13f, 0.28f, 0.17f}, {0.33f, 0.34f, 0.18f},
                            {0.62f, 0.5f, 0.18f},  {0.6f, 0.4f, 0.2f},    {0.5f, 0.24f, 0.12f}, {0.54f, 0.10f, 0.09f},
                            {0.60f, 0.12f, 0.09f}, {0.32f, 0.14f, 0.28f}, {0.93f, 0.89f, 0.81f}, {0.66f, 0.6f, 0.47f},
                            {0.42f, 0.21f, 0.12f}, {0.38f, 0.145f, 0.14f}, {0.36f, 0.24f, 0.17f}, {0.80f, 0.70f, 0.56f}, {0.24f, 0.22f, 0.25f},
                            {0.70f, 0.60f, 0.46f}, {0.64f, 0.47f, 0.20f}, {0.35f, 0.20f, 0.48f}, {0.19f, 0.21f, 0.30f}, {0.16f, 0.34f, 0.34f}, {0.45f, 0.41f, 0.38f}};
constexpr Swatch SW_LEATHER[] = {{0.10f, 0.09f, 0.09f}, {0.20f, 0.13f, 0.09f}, {0.38f, 0.22f, 0.12f}, {0.50f, 0.33f, 0.19f},
                              {0.34f, 0.12f, 0.09f}, {0.27f, 0.27f, 0.17f}, {0.3f, 0.3f, 0.3f},   {0.75f, 0.7f, 0.62f}, {0.29f, 0.195f, 0.16f},
                              {0.17f, 0.17f, 0.20f}, {0.27f, 0.22f, 0.27f}};
constexpr Swatch SW_METAL[] = {{0.22f, 0.22f, 0.25f}, {0.32f, 0.34f, 0.38f}, {0.62f, 0.64f, 0.68f}, {0.44f, 0.34f, 0.23f}, {0.72f, 0.43f, 0.28f},
                            {0.39f, 0.29f, 0.19f}, {0.37f, 0.335f, 0.295f}, {0.62f, 0.40f, 0.29f}, {0.88f, 0.82f, 0.70f}, {0.37f, 0.38f, 0.42f}, {0.32f, 0.50f, 0.47f}, {0.255f, 0.245f, 0.265f}, {0.235f, 0.235f, 0.355f}};
constexpr Swatch SW_TRIM[] = {{0.74f, 0.52f, 0.31f}, {0.94f, 0.76f, 0.40f}, {0.82f, 0.52f, 0.34f}, {0.86f, 0.87f, 0.90f}, {0.64f, 0.48f, 0.27f},
                           {0.18f, 0.18f, 0.20f}, {0.32f, 0.50f, 0.47f}, {0.58f, 0.59f, 0.64f}};
constexpr Swatch SW_LIPS[] = {{0, 0, 0},           {0.7f, 0.45f, 0.42f}, {0.85f, 0.42f, 0.36f}, {0.72f, 0.12f, 0.12f},
                              {0.52f, 0.06f, 0.1f}, {0.55f, 0.15f, 0.32f}, {0.36f, 0.1f, 0.22f}, {0.16f, 0.08f, 0.09f}};
constexpr Swatch SW_GLOW[] = {{1.0f, 0.55f, 0.15f}, {1.0f, 0.85f, 0.6f}, {0.4f, 1.0f, 0.45f}, {0.26f, 0.78f, 1.0f}, {1.0f, 0.2f, 0.15f},
                           {0.7f, 0.35f, 1.0f},  {0.2f, 1.0f, 0.9f},  {1.0f, 0.3f, 0.7f}, {0.55f, 0.015f, 0.035f}, {0.34f, 0.05f, 0.62f}};

template <size_t N>
constexpr int sizeOf(const Swatch (&)[N]) {
    return int(N);
}
const Swatch* palette(ColourSlot c, Species s, int& n) {
    switch (c) {
        case C_SKIN:
            if (s == Species::Automaton) return n = sizeOf(PLATING), PLATING;
            if (s == Species::Ratfolk) return n = sizeOf(FUR), FUR;
            return n = sizeOf(SKIN_HUMAN), SKIN_HUMAN;
        case C_EYES: return n = sizeOf(SW_EYES), SW_EYES;
        case C_HAIR: return n = sizeOf(SW_HAIR), SW_HAIR;
        case C_CLOTH:
        case C_CLOTH2: return n = sizeOf(SW_CLOTH), SW_CLOTH;
        case C_LEATHER: return n = sizeOf(SW_LEATHER), SW_LEATHER;
        case C_METAL: return n = sizeOf(SW_METAL), SW_METAL;
        case C_TRIM: return n = sizeOf(SW_TRIM), SW_TRIM;
        case C_GLOW: return n = sizeOf(SW_GLOW), SW_GLOW;
        case C_LIPS: return n = sizeOf(SW_LIPS), SW_LIPS;
        default: return n = 1, SW_CLOTH;
    }
}

constexpr const char* STYLE_CATEGORY[] = {"FRISUR", "BART"};
constexpr const char* HAIR_N[] = {"KAHL", "KURZ", "ZURUECKGEKAEMMT", "IROKESE", "LANG", "ZOPF", "HAARKNOTEN", "DUTT", "PFERDESCHWANZ", "UNDERCUT", "SEITENSCHEITEL", "LOCKEN", "KANTIG KURZ", "BOB", "KANTIGER ZOPF"};
constexpr const char* BEARD_N[] = {"KEINER", "KOTELETTEN", "VOLLBART", "SPITZBART", "SCHNURRBART", "STOPPELN", "KURZBART", "GEPFLEGTER BART", "GEFLOCHTENER BART"};
constexpr int STYLE_COUNT[] = {int(Hair::Count), int(FacialHair::Count)};
const char* const* STYLE_NAMES[] = {HAIR_N, BEARD_N};
static_assert(sizeof(STYLE_COUNT) / sizeof(int) == size_t(StyleCategory::Count));
static_assert(std::size(HAIR_N) == size_t(Hair::Count));
static_assert(std::size(BEARD_N) == size_t(FacialHair::Count));

constexpr const char* EQUIP_SLOT_N[] = {"KOPF", "SCHULTERN", "OBERTEIL", "HOSE", "SCHUHE", "RUCKSACK", "WAFFE", "NEBENHAND"};
constexpr const char* PROSTHETIC_SLOT_N[] = {"ARM LINKS", "ARM RECHTS", "BEIN LINKS", "BEIN RECHTS", "GESICHT", "ZUSATZGLIED"};

// model 0 is the natural part ("KEINE"; automatons: the standard chassis part)
constexpr ProstheticInfo ARM[] = {{"KEINE", "", 0},
                                  {"UHRWERKARM", "ANGRIFFSTEMPO +8 %", 2},
                                  {"KOLBENARM", "SCHADEN +10 %", 3},
                                  {"DAMPFHAMMERFAUST", "SCHADEN +18 %, TEMPO -6 %", 4}};
constexpr ProstheticInfo LEG[] = {{"KEINE", "", 0}, {"FEDERBEIN", "LAUFTEMPO +5 %", 2}, {"HYDRAULIKBEIN", "AUSWEICHEN -15 % AUSDAUER", 2}};
// Gesicht = the former eye and jaw slots: goggle eyes, respirator face, jaw plate
constexpr ProstheticInfo FACE[] = {{"KEINE", "", 0},
                                   {"MESSINGMONOKEL", "KRITISCH +8 %", 1},
                                   {"PHOSPHOR-OKULARE", "KRITISCH +5 %, SCHADEN +4 %", 2},
                                   {"ATEMREGLER", "AUSDAUER-REGENERATION +20 %", 1},
                                   {"EISENKIEFER", "ERLITTENER SCHADEN -5 %", 1}};
// Zusatzglied on a spine mount; the tail carries the former pressure spine's stats
constexpr ProstheticInfo EXTRA[] = {{"KEINE", "", 0},
                                    {"GREIFARM", "SCHADEN +6 %", 3},
                                    {"DAMPFSCHWANZ", "AUSDAUER +25, AUSWEICHEN -10 %", 3},
                                    {"MANIPULATOR", "ANGRIFFSTEMPO +6 %, KRITISCH +3 %", 3}};
static_assert(sizeof(FACE) / sizeof(FACE[0]) == FACE_COUNT && sizeof(EXTRA) / sizeof(EXTRA[0]) == EXTRA_COUNT);

const ProstheticInfo* prostheticTable(ProstheticSlot s, int& n) {
    switch (s) {
        case P_ARM_L:
        case P_ARM_R: return n = 4, ARM;
        case P_LEG_L:
        case P_LEG_R: return n = 3, LEG;
        case P_FACE: return n = FACE_COUNT, FACE;
        case P_EXTRA: return n = EXTRA_COUNT, EXTRA;
        default: return n = 1, ARM;
    }
}

void put(std::vector<uint8_t>& out, const uint8_t* data, size_t n) {
    out.push_back(uint8_t(n));
    out.insert(out.end(), data, data + n);
}
bool take(const std::vector<uint8_t>& in, size_t& at, uint8_t* data, size_t n) {
    if (at >= in.size()) return false;
    const size_t stored = in[at++];
    if (at + stored > in.size()) return false;
    for (size_t i = 0; i < stored; ++i)
        if (i < n) data[i] = in[at + i];  // newer fields beyond n are ignored, missing ones keep defaults
    at += stored;
    return true;
}
}  // namespace

const SliderInfo& sliderInfo(Slider s) { return SLIDERS[std::min<size_t>(s, SL_COUNT - 1)]; }
const char* sliderGroupName(SliderGroup g) {
    constexpr const char* N[] = {"KOERPER", "KOPF", "AUGEN", "NASE · MUND · OHREN", "MERKMALE"};
    return N[std::min<size_t>(g, G_COUNT - 1)];
}
const char* speciesName(Species s) {
    switch (s) {
        case Species::Human: return "MENSCH";
        case Species::Automaton: return "AUTOMAT";
        case Species::Ratfolk: return "RATTENVOLK";
        case Species::Elf: return "ELF";
        case Species::Dwarf: return "ZWERG";
        default: return "?";
    }
}

const char* colourSlotName(ColourSlot c, Species s) {
    switch (c) {
        case C_SKIN: return s == Species::Automaton ? "GEHAEUSE" : s == Species::Ratfolk ? "FELL" : "HAUT";
        case C_EYES: return "AUGEN";
        case C_HAIR: return "HAARE";
        case C_CLOTH: return "STOFF";
        case C_CLOTH2: return "STOFF 2";
        case C_LEATHER: return "LEDER";
        case C_METAL: return "METALL";
        case C_TRIM: return "BESCHLAEGE";
        case C_GLOW: return "LEUCHTEN";
        case C_LIPS: return "LIPPEN";
        default: return "?";
    }
}
int paletteSize(ColourSlot c, Species s) {
    int n;
    palette(c, s, n);
    return n;
}
Vec3 paletteColour(ColourSlot c, Species s, int index) {
    int n;
    const Swatch* p = palette(c, s, n);
    const Swatch& w = p[std::clamp(index, 0, n - 1)];
    return {w.r, w.g, w.b};
}

const char* prostheticSlotName(ProstheticSlot s) { return PROSTHETIC_SLOT_N[std::min<size_t>(s, P_COUNT - 1)]; }
int prostheticModels(ProstheticSlot s) {
    int n;
    prostheticTable(s, n);
    return n;
}
const ProstheticInfo& prostheticInfo(ProstheticSlot s, int model) {
    int n;
    const ProstheticInfo* t = prostheticTable(s, n);
    return t[std::clamp(model, 0, n - 1)];
}

const char* equipSlotName(EquipSlot s) { return EQUIP_SLOT_N[std::min<size_t>(s, EQ_COUNT - 1)]; }
const char* editorGroupName(EditorGroup g) {
    constexpr const char* N[] = {"AUSSEHEN", "AUSRUESTUNG", "PROTHESEN"};
    return N[std::min<size_t>(size_t(g), size_t(EditorGroup::Count) - 1)];
}

const char* styleCategoryName(StyleCategory c) { return STYLE_CATEGORY[std::min<size_t>(size_t(c), size_t(StyleCategory::Count) - 1)]; }
int styleOptions(StyleCategory c) { return STYLE_COUNT[std::min<size_t>(size_t(c), size_t(StyleCategory::Count) - 1)]; }
const char* styleOptionName(StyleCategory c, int option) {
    const size_t k = std::min<size_t>(size_t(c), size_t(StyleCategory::Count) - 1);
    return STYLE_NAMES[k][std::clamp(option, 0, STYLE_COUNT[k] - 1)];
}

void Appearance::set(Slider k, float v01) { sliders[k] = uint8_t(std::lround(std::clamp(v01, 0.0f, 1.0f) * 255.0f)); }

Weapon Appearance::weapon() const { return item(EQ_WEAPON) ? Weapon(itemInfo(item(EQ_WEAPON)).piece) : Weapon::None; }
Offhand Appearance::offhand() const { return item(EQ_OFFHAND) ? Offhand(itemInfo(item(EQ_OFFHAND)).piece) : Offhand::None; }

float Appearance::heightScale() const {
    constexpr float STATURE_OF_SHORTER_TORSO = 1.10f;
    // MakeHuman bodies are fitted to the rig's hip height, which makes the feminine base mesh (shorter legs
    // relative to its stature) about 1.82 m against 1.76 m for the masculine one: scale it back to ~1.69 m
    const float fem = std::clamp((s(SL_BUILD) - 0.2f) / 0.6f, 0.0f, 1.0f);
    return STATURE_OF_SHORTER_TORSO * (1.0f + 0.07f * c(SL_HEIGHT)) * (1.0f - 0.07f * fem) * speciesFigure(species).stature;
}

float Appearance::heroicScale() const { return heightScale() * HERO_GROWTH; }

void Appearance::sanitize() {
    if (uint8_t(species) >= uint8_t(Species::Count)) species = Species::Human;
    for (int c = 0; c < C_COUNT; ++c) colours[size_t(c)] = uint8_t(std::min(int(colours[size_t(c)]), paletteSize(ColourSlot(c), species) - 1));
    for (size_t k = 0; k < styles.size(); ++k) styles[k] = uint8_t(std::min(int(styles[k]), STYLE_COUNT[k] - 1));
    for (int e = 0; e < EQ_COUNT; ++e)  // unknown items, items in the wrong slot or for another species: empty
        if (!canEquip(species, equipment[size_t(e)], EquipSlot(e))) equipment[size_t(e)] = ITEM_NONE;
    for (int e = 0; e < EQ_COUNT; ++e)
        if (!relicIn(*this, EquipSlot(e))) relics[size_t(e)] = 0;
    for (int p = 0; p < P_COUNT; ++p) prosthetics[size_t(p)] = uint8_t(std::min(int(prosthetics[size_t(p)]), prostheticModels(ProstheticSlot(p)) - 1));
    for (int e = 0; e < EQ_ARMOUR_SLOTS; ++e) {  // channels of an empty slot are cleared; entries past the palette end clamp
        auto& pc = pieceColours[size_t(e)];
        if (!equipment[size_t(e)]) pc.fill(0);
        const auto ch = pieceChannels(equipment[size_t(e)]);
        for (int k = 0; k < PIECE_COLOURS; ++k)
            if (pc[size_t(k)]) pc[size_t(k)] = uint8_t(std::min(int(pc[size_t(k)]), paletteSize(colourOf(ch[size_t(k)]), species)));
    }
    beardColour = uint8_t(std::min(int(beardColour), paletteSize(C_HAIR, species)));
    if (species == Species::Automaton) {
        styles[size_t(StyleCategory::Hair)] = 0;
        styles[size_t(StyleCategory::FacialHair)] = 0;
        face = hairStyle = beardStyle = 0;
    } else {
        mechanicalHead = 0;
    }
    if (species == Species::Ratfolk) styles[size_t(StyleCategory::FacialHair)] = beardStyle = 0;
}

std::vector<uint8_t> Appearance::encode() const {
    std::vector<uint8_t> out;
    const bool showsRelics = std::any_of(relics.begin(), relics.end(), [](uint8_t r) { return r != 0; });
    const auto appended = extras();
    const bool showsExtras = appended != decltype(appended){};
    out.push_back(showsExtras ? VERSION : showsRelics ? VERSION_WITH_RELICS : VERSION_WITHOUT_RELICS);
    out.push_back(uint8_t(species));
    put(out, sliders.data(), sliders.size());
    put(out, colours.data(), colours.size());
    put(out, styles.data(), styles.size());
    put(out, equipment.data(), equipment.size());
    put(out, prosthetics.data(), prosthetics.size());
    // piece colours, sparse: (armour slot * PIECE_COLOURS + channel, value) for every channel that is set
    std::vector<uint8_t> pieces;
    for (size_t e = 0; e < pieceColours.size(); ++e)
        for (size_t k = 0; k < size_t(PIECE_COLOURS); ++k)
            if (pieceColours[e][k]) pieces.insert(pieces.end(), {uint8_t(e * PIECE_COLOURS + k), pieceColours[e][k]});
    put(out, pieces.data(), pieces.size());
    if (showsRelics || showsExtras) put(out, relics.data(), relics.size());
    if (showsExtras) put(out, appended.data(), appended.size());
    return out;
}

namespace {
/**
 * Version 1 records: one style option per outfit category (hair, beard, headwear, torso, legwear, footwear,
 * handwear, shoulders, back, weapon, offhand) and the prosthetic slots arm l/r, leg l/r, eyes, jaw, spine, core.
 * Outfit pieces become the items with that look; gloves and the scarf fold into the top (the plain top when no
 * variant has them), eyes win over the jaw in the merged face slot, the pressure spine becomes the steam tail and
 * the boiler heart the boiler pack (its stats moved there), unless the back already holds one.
 */
void migrateV1(const std::array<uint8_t, 11>& st, const std::array<uint8_t, 8>& pr, Appearance& a) {
    enum { HAIR, BEARD, HEAD, TORSO, LEGS, FEET, HANDS, SHOULDERS, BACK, WEAPON, OFFHAND };
    a.styles[size_t(StyleCategory::Hair)] = st[HAIR];
    a.styles[size_t(StyleCategory::FacialHair)] = st[BEARD];
    auto put1 = [&](EquipSlot s, int piece, int variant = 0) {
        const int id = findItem(s, piece, variant);
        a.equipment[s] = uint8_t(std::max(id, 0));
    };
    put1(EQ_HEAD, st[HEAD]);
    put1(EQ_SHOULDERS, st[SHOULDERS]);
    put1(EQ_TROUSERS, st[LEGS]);
    put1(EQ_SHOES, st[FEET]);
    put1(EQ_WEAPON, st[WEAPON]);
    put1(EQ_OFFHAND, st[OFFHAND]);
    // top: the closest variant with the old gloves and scarf
    const int gloves = st[HANDS] == 1 ? int(TV_GLOVES) : st[HANDS] == 2 ? int(TV_GAUNTLETS) : 0, scarf = st[BACK] == 2 ? int(TV_SCARF) : 0;
    int top = ITEM_NONE;
    if (st[TORSO] != 0)
        for (int v : {gloves | scarf, gloves, scarf, 0})
            if (const int id = findItem(EQ_TOP, st[TORSO], v); id > 0) {
                top = id;
                break;
            }
    for (int id = 1; top == ITEM_NONE && st[TORSO] != 0 && id < itemCount(); ++id)  // only a variant has that look
        if (itemInfo(id).slot == EQ_TOP && itemInfo(id).piece == st[TORSO]) top = id;
    a.equipment[EQ_TOP] = uint8_t(top);
    a.equipment[EQ_BACKPACK] = uint8_t(st[BACK] == 1 || pr[7] > 0 ? IT_BOILER : ITEM_NONE);
    for (int p = 0; p < 4; ++p) a.prosthetics[size_t(p)] = pr[size_t(p)];
    a.prosthetics[P_FACE] = pr[4] == 1 ? FACE_MONOCLE : pr[4] == 2 ? FACE_OCULARS : pr[5] == 1 ? FACE_RESPIRATOR : pr[5] == 2 ? FACE_IRON_JAW : FACE_NONE;
    a.prosthetics[P_EXTRA] = pr[6] > 0 ? EXTRA_TAIL : EXTRA_NONE;
}
}  // namespace

bool Appearance::decode(const std::vector<uint8_t>& bytes, Appearance& out) {
    if (bytes.size() < 2 || bytes[0] < 1 || bytes[0] > VERSION) return false;
    Appearance a;
    a.species = Species(bytes[1]);
    size_t at = 2;
    if (!take(bytes, at, a.sliders.data(), a.sliders.size()) || !take(bytes, at, a.colours.data(), a.colours.size())) return false;
    if (bytes[0] == 1) {
        std::array<uint8_t, 11> st{};
        std::array<uint8_t, 8> pr{};
        if (!take(bytes, at, st.data(), st.size()) || !take(bytes, at, pr.data(), pr.size())) return false;
        if (uint8_t(a.species) >= uint8_t(Species::Count)) return false;
        migrateV1(st, pr, a);
    } else if (!take(bytes, at, a.styles.data(), a.styles.size()) || !take(bytes, at, a.equipment.data(), a.equipment.size()) ||
               !take(bytes, at, a.prosthetics.data(), a.prosthetics.size())) {
        return false;
    } else if (bytes[0] >= 3) {
        std::array<uint8_t, size_t(EQ_ARMOUR_SLOTS * PIECE_COLOURS * 2)> pieces{};
        if (at >= bytes.size() || bytes[at] % 2 || bytes[at] > pieces.size() || !take(bytes, at, pieces.data(), pieces.size())) return false;
        for (size_t i = 0; i < pieces.size(); i += 2) {
            if (!pieces[i + 1]) continue;
            if (pieces[i] >= EQ_ARMOUR_SLOTS * PIECE_COLOURS) return false;
            a.pieceColours[pieces[i] / PIECE_COLOURS][pieces[i] % PIECE_COLOURS] = pieces[i + 1];
        }
        if (bytes[0] >= VERSION_WITH_RELICS && !take(bytes, at, a.relics.data(), a.relics.size())) return false;
        if (bytes[0] >= VERSION) {
            std::array<uint8_t, EXTRA_BYTES> appended{};
            if (!take(bytes, at, appended.data(), appended.size())) return false;
            a.face = appended[0], a.hairStyle = appended[1], a.beardStyle = appended[2];
            a.mechanicalHead = appended[3], a.beardColour = appended[4];
        }
    }
    a.sanitize();
    out = a;
    return true;
}

std::string Appearance::toHex() const {
    static const char* digits = "0123456789abcdef";
    std::string s;
    for (uint8_t b : encode()) {
        s += digits[b >> 4];
        s += digits[b & 15];
    }
    return s;
}

bool Appearance::fromHex(const std::string& hex, Appearance& out) {
    auto nib = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    if (hex.size() % 2) return false;
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i < hex.size(); i += 2) {
        const int a = nib(hex[i]), b = nib(hex[i + 1]);
        if (a < 0 || b < 0) return false;
        bytes.push_back(uint8_t(a * 16 + b));
    }
    return decode(bytes, out);
}

namespace {
void dropAverageFaceCorrectives(const Appearance& shape, std::vector<uint8_t>& bytes) {
    constexpr size_t SLIDER_LENGTH_BYTE = 2;
    constexpr uint8_t AVERAGE = 128;
    const auto correctives = shape.sliders.begin() + SL_FIRST_FACE_CORRECTIVE;
    if (!std::all_of(correctives, shape.sliders.end(), [](uint8_t v) { return v == AVERAGE; })) return;
    const auto firstDropped = bytes.begin() + SLIDER_LENGTH_BYTE + 1 + SL_FIRST_FACE_CORRECTIVE;
    bytes.erase(firstDropped, firstDropped + (SL_COUNT - SL_FIRST_FACE_CORRECTIVE));
    bytes[SLIDER_LENGTH_BYTE] = uint8_t(SL_FIRST_FACE_CORRECTIVE);
}
}  // namespace

uint64_t Appearance::hash() const {
    Appearance shape = *this;
    for (auto& pc : shape.pieceColours) pc.fill(0);
    shape.face = shape.hairStyle = shape.beardStyle = shape.mechanicalHead = shape.beardColour = 0;
    shape.relics.fill(0);
    std::vector<uint8_t> bytes = shape.encode();
    bytes[0] = 2;
    bytes.pop_back();
    dropAverageFaceCorrectives(shape, bytes);
    for (size_t e = 0; e < relics.size(); ++e)
        if (relics[e]) bytes.insert(bytes.end(), {uint8_t(e), relics[e]});
    const auto appended = extras();
    if (appended != decltype(appended){}) bytes.insert(bytes.end(), appended.begin(), appended.end());
    uint64_t h = 1469598103934665603ull;
    for (uint8_t b : bytes) h = (h ^ b) * 1099511628211ull;
    return h;
}

Appearance randomAppearance(Species s, uint32_t seed) {
    Rng rng(seed * 2654435761u + uint32_t(s) * 97u + 13u);
    Appearance a;
    a.species = s;
    for (int k = 0; k < SL_FIRST_FACE_CORRECTIVE; ++k) {
        const float spread = rng.chance(0.15) ? 0.5f : 0.22f;
        a.set(Slider(k), 0.5f + float(rng.range(-spread, spread) + rng.range(-spread, spread)) * 0.5f);
    }
    for (int c = 0; c < C_COUNT; ++c) a.colours[size_t(c)] = uint8_t(rng.nextU32() % uint32_t(paletteSize(ColourSlot(c), s)));
    auto pick = [&](StyleCategory c, std::initializer_list<int> options) {
        a.styles[size_t(c)] = uint8_t(*(options.begin() + rng.nextU32() % options.size()));
    };
    auto wear = [&](std::initializer_list<int> options) {  // ITEM_NONE in the list = the slot may stay empty
        const int id = *(options.begin() + rng.nextU32() % options.size());
        if (id != ITEM_NONE) equip(a, id);
    };
    pick(StyleCategory::Hair, {1, 2, 3, 4, 5, 6, 7, 0, 8, 9, 10, 11});
    pick(StyleCategory::FacialHair, {0, 0, 1, 2, 3, 4, 5, 6});
    // crowds are always dressed: top, trousers and shoes are never empty
    wear({ITEM_NONE, ITEM_NONE, IT_GOGGLES, IT_TOP_HAT, IT_BOWLER, IT_FLAT_CAP, IT_HOOD, IT_GAS_MASK});
    wear({IT_SHIRT, IT_WAISTCOAT, IT_GREATCOAT, IT_JACKET, IT_APRON, IT_PLATED, IT_WORK_APRON, IT_STREET_JACKET, IT_WAISTCOAT_SCARF, IT_JACKET_GAUNTLETS});
    wear({IT_TROUSERS, IT_TROUSERS, IT_BREECHES, IT_SKIRT, IT_GREAVES});
    wear({IT_BOOTS, IT_WORK_BOOTS});
    wear({ITEM_NONE, ITEM_NONE, IT_PAULDRON, IT_PAULDRONS, IT_MANTLE});
    wear({ITEM_NONE, ITEM_NONE, IT_BOILER, IT_SATCHEL});
    wear({IT_SABRE, IT_CLEAVER, IT_HAMMER, IT_LANTERN_STAFF});
    wear({ITEM_NONE, ITEM_NONE, IT_RIOT_SHIELD, IT_OFF_CLEAVER});
    for (int p = 0; p < P_COUNT; ++p)  // a few augments, kept within the pressure capacity
        if (rng.chance(s == Species::Automaton ? 0.5 : 0.25)) {
            Appearance b = a;
            b.prosthetics[size_t(p)] = uint8_t(1 + rng.nextU32() % uint32_t(prostheticModels(ProstheticSlot(p)) - 1));
            if (!augmentStats(b).overloaded()) a = b;
        }
    a.sanitize();
    return a;
}

int presetCount(Species s) { return s == Species::Human ? 4 : hasHumanBody(s) ? 2 : 3; }

const char* presetName(Species s, int index) {
    static constexpr const char* HUMAN[] = {"KESSELFLICKER", "AGENTIN", "STRASSENDOKTOR", "VAGABUND"};
    static constexpr const char* AUTOMATON[] = {"WACHMODELL", "LAUFBURSCHE", "GIESSEREI-KOLOSS"};
    static constexpr const char* RAT[] = {"KANALSCHLEICHER", "APOTHEKERIN", "SCHROTTKOENIG"};
    static constexpr const char* ELF[] = {"GLASWAECHTERIN", "UHRENLESER"};
    static constexpr const char* DWARF[] = {"KESSELMEISTERIN", "STOLLENSCHMIED"};
    const int i = std::clamp(index, 0, presetCount(s) - 1);
    if (s == Species::Elf) return ELF[i];
    if (s == Species::Dwarf) return DWARF[i];
    return s == Species::Automaton ? AUTOMATON[i] : s == Species::Ratfolk ? RAT[i] : HUMAN[i];
}

constexpr uint8_t AMBER_EYES = 6;

Appearance presetAppearance(Species s, int index) {
    Appearance a;
    a.species = s;
    auto st = [&](StyleCategory c, int v) { a.styles[size_t(c)] = uint8_t(v); };
    auto wear = [&](std::initializer_list<int> items) {
        for (int id : items) equip(a, id);
    };
    auto col = [&](ColourSlot c, int v) { a.colours[c] = uint8_t(v); };
    auto sl = [&](Slider k, float v) { a.set(k, v); };
    const int i = std::clamp(index, 0, presetCount(s) - 1);
    if (s == Species::Elf || s == Species::Dwarf) {
        a = nakedAppearance(s, i == 0);
        if (s == Species::Elf) wear({IT_WAISTCOAT, IT_LEGGINGS, IT_HIGH_BOOTS, IT_SABRE});
        else wear({IT_WORK_APRON, IT_TROUSERS, IT_WORK_BOOTS, IT_HAMMER});
        col(C_CLOTH, s == Species::Elf ? 5 : 16), col(C_LEATHER, 2);
    } else if (s == Species::Human) {
        switch (i) {
            case 0:  // boiler mender: rolled sleeves, work apron and gloves, piston arm
                sl(SL_MUSCLE, 0.7f), sl(SL_JAW, 0.65f), sl(SL_SHOULDERS, 0.62f), sl(SL_BUILD, 0.1f);
                st(StyleCategory::Hair, 1), st(StyleCategory::FacialHair, 1);
                wear({IT_GOGGLES, IT_WORK_APRON, IT_TROUSERS, IT_WORK_BOOTS, IT_HAMMER});
                col(C_SKIN, 3), col(C_HAIR, 2), col(C_CLOTH, 2), col(C_CLOTH2, 15), col(C_LEATHER, 2), col(C_GLOW, 0), col(C_EYES, 4);
                a.prosthetics[P_ARM_R] = 2;
                break;
            case 1:  // agent: corset with gloves, leggings, thigh boots, short cape, oculars
                sl(SL_BUILD, 0.94f), sl(SL_HEIGHT, 0.6f), sl(SL_CHEEKBONES, 0.7f), sl(SL_EYE_TILT, 0.64f), sl(SL_LIP_UPPER, 0.6f), sl(SL_LASHES, 0.85f);
                sl(SL_WAIST, 0.32f), sl(SL_HIPS, 0.6f);
                col(C_LIPS, 3);
                st(StyleCategory::Hair, 7);
                wear({IT_CORSET_GLOVES, IT_LEGGINGS, IT_HIGH_BOOTS, IT_SABRE, IT_MANTLE});
                col(C_SKIN, 1), col(C_HAIR, 0), col(C_CLOTH, 0), col(C_CLOTH2, 12), col(C_LEATHER, 0), col(C_GLOW, 6), col(C_EYES, 2);
                a.prosthetics[P_FACE] = FACE_OCULARS;
                break;
            case 2:  // street doctor: waistcoat, top hat, lantern staff, respirator face
                sl(SL_BUILD, 0.35f), sl(SL_WEIGHT, 0.4f), sl(SL_AGE, 0.75f), sl(SL_NOSE_LENGTH, 0.7f), sl(SL_FACE_LENGTH, 0.65f);
                st(StyleCategory::Hair, 2), st(StyleCategory::FacialHair, 4);
                wear({IT_TOP_HAT, IT_WAISTCOAT, IT_TROUSERS, IT_BOOTS, IT_LANTERN_STAFF, IT_SATCHEL});
                col(C_SKIN, 2), col(C_HAIR, 10), col(C_CLOTH, 11), col(C_CLOTH2, 14), col(C_LEATHER, 1), col(C_GLOW, 2), col(C_TRIM, 0);
                a.prosthetics[P_FACE] = FACE_RESPIRATOR;
                break;
            default:  // vagabond: street jacket with scarf, cleavers, spring leg, a claw arm on the back
                sl(SL_BUILD, 0.6f), sl(SL_WEIGHT, 0.3f), sl(SL_FACE_WIDTH, 0.4f), sl(SL_EYE_SIZE, 0.6f);
                st(StyleCategory::Hair, 3);
                wear({IT_STREET_JACKET, IT_BREECHES, IT_BOOTS, IT_CLEAVER, IT_OFF_CLEAVER});
                col(C_SKIN, 6), col(C_HAIR, 12), col(C_CLOTH, 10), col(C_CLOTH2, 5), col(C_LEATHER, 0), col(C_GLOW, 7), col(C_EYES, 6);
                a.prosthetics[P_LEG_L] = 1;
                a.prosthetics[P_EXTRA] = EXTRA_CLAW;
                break;
        }
    } else if (s == Species::Automaton) {
        a.colours[C_EYES] = AMBER_EYES;
        switch (i) {
            case 0:  // watch model: gunmetal, riot shield, helmet
                sl(SL_MUSCLE, 0.75f), sl(SL_SHOULDERS, 0.7f), sl(SL_PLATING, 0.7f);
                wear({IT_IRON_HELM, IT_PAULDRONS, IT_SABRE, IT_RIOT_SHIELD});
                col(C_SKIN, 3), col(C_METAL, 0), col(C_TRIM, 0), col(C_GLOW, 3), col(C_CLOTH, 3);
                break;
            case 1:  // errand boy: slender brass, flat cap, waistcoat and scarf, manipulator arms
                sl(SL_MUSCLE, 0.25f), sl(SL_WEIGHT, 0.3f), sl(SL_HEIGHT, 0.35f), sl(SL_EYE_SIZE, 0.7f), sl(SL_STACKS, 0.2f);
                wear({IT_FLAT_CAP, IT_WAISTCOAT_SCARF, IT_CLEAVER});
                col(C_SKIN, 0), col(C_CLOTH, 12), col(C_CLOTH2, 9), col(C_GLOW, 0), col(C_TRIM, 2);
                a.prosthetics[P_EXTRA] = EXTRA_MANIPULATOR;
                break;
            default:  // foundry colossus: huge, boiler back, hammer
                sl(SL_MUSCLE, 1.0f), sl(SL_WEIGHT, 0.85f), sl(SL_HEIGHT, 0.85f), sl(SL_SHOULDERS, 0.9f), sl(SL_STACKS, 0.9f), sl(SL_HEAD, 0.3f);
                wear({IT_BOILER, IT_HAMMER, IT_PAULDRON});
                col(C_SKIN, 2), col(C_METAL, 0), col(C_TRIM, 4), col(C_GLOW, 0);
                a.prosthetics[P_ARM_R] = 3;
                break;
        }
    } else {
        switch (i) {
            case 0:  // sewer prowler: hood, rags, cleavers
                sl(SL_BUILD, 0.3f), sl(SL_WEIGHT, 0.25f), sl(SL_MUZZLE, 0.65f), sl(SL_TAIL, 0.7f);
                st(StyleCategory::Hair, 0);
                wear({IT_HOOD, IT_RAGS, IT_BREECHES, IT_CLEAVER, IT_OFF_CLEAVER});
                col(C_SKIN, 0), col(C_CLOTH, 7), col(C_CLOTH2, 1), col(C_LEATHER, 1), col(C_EYES, 5), col(C_GLOW, 2);
                break;
            case 1:  // apothecary: robe, goggles pushed up, monocle, lantern staff
                sl(SL_BUILD, 0.85f), sl(SL_EYE_SIZE, 0.65f), sl(SL_EAR_SIZE, 0.7f), sl(SL_LASHES, 0.8f), sl(SL_MUZZLE, 0.35f);
                a.prosthetics[P_FACE] = FACE_MONOCLE;
                st(StyleCategory::Hair, 0);
                wear({IT_GOGGLES, IT_ROBE, IT_LANTERN_STAFF, IT_BOOTS, IT_SATCHEL});
                col(C_SKIN, 2), col(C_HAIR, 9), col(C_CLOTH, 14), col(C_CLOTH2, 6), col(C_LEATHER, 2), col(C_EYES, 5), col(C_GLOW, 2);
                break;
            default:  // scrap king: plated coat, goggles, clockwork arm, boiler pack, steam tail
                sl(SL_MUSCLE, 0.75f), sl(SL_WEIGHT, 0.7f), sl(SL_MUZZLE, 0.4f), sl(SL_WHISKERS, 0.9f);
                st(StyleCategory::Hair, 3);
                wear({IT_GOGGLES, IT_PLATED, IT_GREAVES, IT_WORK_BOOTS, IT_MANTLE, IT_HAMMER, IT_BOILER});
                col(C_SKIN, 1), col(C_HAIR, 14), col(C_CLOTH, 12), col(C_CLOTH2, 8), col(C_METAL, 4), col(C_GLOW, 4), col(C_EYES, 9);
                a.prosthetics[P_ARM_L] = 1;
                break;
        }
    }
    a.sanitize();
    return a;
}

bool feminineSkin(const Appearance& a) { return a.s(SL_BUILD) >= 0.5f; }

namespace {

constexpr float DEFINED_FROM_MUSCLE = 0.35f, FULLY_DEFINED_MASCULINE = 0.9f, FULLY_DEFINED_FEMININE = 0.585f;
constexpr float DEFINITION_FADES_FROM_WEIGHT = 0.35f, DEFINITION_GONE_WEIGHT = 0.75f;

float muscleDefinition(const Appearance& a) {
    const float fullyDefined = FULLY_DEFINED_MASCULINE + (FULLY_DEFINED_FEMININE - FULLY_DEFINED_MASCULINE) * a.s(SL_BUILD);
    const float muscle = float(mm::smoothstep(DEFINED_FROM_MUSCLE, fullyDefined, a.s(SL_MUSCLE)));
    const float lean = 1.0f - float(mm::smoothstep(DEFINITION_FADES_FROM_WEIGHT, DEFINITION_GONE_WEIGHT, a.s(SL_WEIGHT)));
    return muscle * lean;
}

constexpr float DEFINITION_OF_A_BARE_CHEST = 1.0f;

float shownMuscle(const Appearance& a) {
    const bool bareChested = !feminineSkin(a) && classSetOf(a.item(EQ_TOP)) == ClassSet::Herzbrecher;
    return bareChested ? std::max(muscleDefinition(a), DEFINITION_OF_A_BARE_CHEST) : muscleDefinition(a);
}

}  // namespace


Appearance nakedAppearance(Species s, bool feminine) {
    Appearance a;
    a.species = s;
    a.set(SL_BUILD, feminine ? 0.85f : 0.15f);
    a.set(SL_MUSCLE, feminine ? 0.66f : 0.86f), a.set(SL_WEIGHT, 0.36f), a.set(SL_WAIST, feminine ? 0.40f : 0.20f), a.set(SL_SHOULDERS, 0.58f);
    const auto styled = [&](Hair hair, FacialHair beard) {
        a.styles[size_t(StyleCategory::Hair)] = uint8_t(hair);
        a.styles[size_t(StyleCategory::FacialHair)] = uint8_t(feminine ? FacialHair::None : beard);
    };
    const auto coloured = [&](int skin, int eyes, int hair) {
        a.colours[C_SKIN] = uint8_t(skin), a.colours[C_EYES] = uint8_t(eyes), a.colours[C_HAIR] = uint8_t(hair);
    };
    a.colours[C_CLOTH2] = 15;
    switch (s) {
        case Species::Elf:
            styled(Hair::Long, FacialHair::None);
            if (feminine) coloured(1, VIOLET_EYES, SILVER_HAIR), a.colours[C_METAL] = SILVER_METAL, a.colours[C_GLOW] = GREEN_GLOW;
            else coloured(2, EMERALD_EYES, 17);
            break;
        case Species::Dwarf:
            styled(Hair::Braid, FacialHair::BraidedBeard);
            coloured(3, feminine ? EMERALD_EYES : GOLDEN_EYES, 6);
            a.set(SL_MUSCLE, feminine ? 0.72f : 0.95f), a.set(SL_WEIGHT, 0.45f);
            break;
        case Species::Ratfolk: coloured(0, 6, 2); break;
        case Species::Automaton: a.colours[C_EYES] = AMBER_EYES; break;
        case Species::Human:
            styled(feminine ? Hair::Long : Hair::SweptBack, FacialHair::ShortBeard);
            coloured(4, ICE_BLUE_EYES, 2);
            break;
        default: break;
    }
    a.sanitize();
    return a;
}

namespace {

struct NamedLook {
    const char* name;
    Species species;
    bool feminine;
};
constexpr NamedLook NAMED_LOOKS[] = {
    {"mensch-w", Species::Human, true}, {"mensch-m", Species::Human, false}, {"elf-w", Species::Elf, true}, {"elf-m", Species::Elf, false},
    {"zwerg-w", Species::Dwarf, true}, {"zwerg-m", Species::Dwarf, false}, {"ratte-w", Species::Ratfolk, true}, {"ratte", Species::Ratfolk, false},
    {"automat-w", Species::Automaton, true}, {"automat", Species::Automaton, false}};

bool wearStyle(Appearance& a, StyleCategory category, const char* const* names, int count, const std::string& name) {
    for (int k = 0; k < count; ++k)
        if (name == names[k]) return a.styles[size_t(category)] = uint8_t(k), true;
    return false;
}

bool wearCatalogPart(Appearance& a, const std::string& id) {
    const CivilCatalog& catalog = civilCatalog();
    const auto wear = [](uint8_t& field, int index) {
        if (index < 0) return false;
        field = uint8_t(index + 1);
        return true;
    };
    return wear(a.face, catalog.faceIndex(id)) || wear(a.hairStyle, catalog.hairIndex(id)) || wear(a.beardStyle, catalog.beardIndex(id)) ||
           wear(a.mechanicalHead, catalog.headIndex(id));
}

bool wearColour(Appearance& a, const std::string& setting) {
    const size_t equals = setting.find('=');
    if (equals == std::string::npos) return false;
    const std::string key = setting.substr(0, equals);
    const int value = std::atoi(setting.c_str() + equals + 1);
    if (key == "bartfarbe") return a.beardColour = uint8_t(value + 1), true;
    if (key == "haarfarbe") return a.colours[C_HAIR] = uint8_t(value), true;
    if (key == "haut") return a.colours[C_SKIN] = uint8_t(value), true;
    return false;
}

bool wearPart(Appearance& a, const std::string& part) {
    return wearStyle(a, StyleCategory::Hair, HAIR_N, int(Hair::Count), part) ||
           wearStyle(a, StyleCategory::FacialHair, BEARD_N, int(FacialHair::Count), part) || wearCatalogPart(a, part) || wearColour(a, part);
}

}  // namespace

Appearance dressedAs(const Appearance& wearer, const Appearance& outfit) {
    Appearance look = wearer;
    look.equipment = outfit.equipment;
    look.pieceColours = outfit.pieceColours;
    look.relics = outfit.relics;
    for (ColourSlot dyed : {C_CLOTH, C_CLOTH2, C_LEATHER, C_METAL, C_TRIM, C_GLOW}) look.colours[dyed] = outfit.colours[dyed];
    look.sanitize();
    return look;
}

bool parseLook(const std::string& text, Appearance& out) {
    const size_t slash = text.find('/');
    const std::string name = text.substr(0, slash);
    for (const NamedLook& look : NAMED_LOOKS) {
        if (name != look.name) continue;
        out = nakedAppearance(look.species, look.feminine);
        for (size_t at = slash; at != std::string::npos;) {
            const size_t next = text.find('/', at + 1);
            if (!wearPart(out, text.substr(at + 1, next == std::string::npos ? next : next - at - 1))) return false;
            at = next;
        }
        out.sanitize();
        return true;
    }
    return Appearance::fromHex(text, out);
}

constexpr float FURNACE_EYES = 1.9f;

std::array<SlotMaterial, SLOT_COUNT> slotMaterials(const Appearance& a) {
    std::array<SlotMaterial, SLOT_COUNT> m{};
    auto colour = [&](ColourSlot c) { return srgb(paletteColour(c, a.species, a.colours[c])); };
    const Species sp = a.species;
    // body surface: skin, fur or plating
    if (sp == Species::Automaton) {
        const int k = a.colours[C_SKIN];
        const bool enamel = k >= 6, patina = k == 5;
        m[SKIN] = {colour(C_SKIN), enamel ? 0.32f : patina ? 0.7f : 0.34f, enamel ? 0.0f : patina ? 0.35f : 1.0f, 0, 2};
        m[FLESH] = {srgb({0.20f, 0.175f, 0.16f}), 0.7f, 0, 0, 3};  // rubber hoses, joint boots
    } else if (sp == Species::Ratfolk) {
        m[SKIN] = {colour(C_SKIN), 0.8f, 0, 0, 11};
        m[SKIN].detailLayer = feminineSkin(a) ? 0 : 1;
        m[SKIN].hideTop = a.equipment[EQ_TOP] != 0;
        m[SKIN].hideShorts = a.equipment[EQ_TROUSERS] != 0;
        m[SKIN].muscleRelief = shownMuscle(a);
        m[FLESH] = {srgb({0.8f, 0.56f, 0.54f}), 0.55f, 0, 0, 4};   // ears, paws, tail
    } else {
        m[SKIN] = {colour(C_SKIN), 0.52f, 0, 0, 4};
        m[FLESH] = m[SKIN];
        m[SKIN].detailLayer = feminineSkin(a) ? 0 : 1;
        m[SKIN].hideTop = a.equipment[EQ_TOP] != 0;
        m[SKIN].hideShorts = a.equipment[EQ_TROUSERS] != 0;
        m[SKIN].muscleRelief = shownMuscle(a);
        m[SKIN].brows = 0.15f + 0.95f * a.s(SL_BROWS);
        const Vec3 visibleOnFairHair = colour(C_HAIR) * 0.33f + srgb({0.12f, 0.09f, 0.07f}) * 0.35f;
        m[SKIN].browColour = visibleOnFairHair + (colour(C_HAIR) - visibleOnFairHair) * std::max(a.c(SL_BROW_SOFTNESS), 0.0f) * BROW_SOFTNESS_TOWARDS_HAIR;
    }
    m[CLOTH] = {colour(C_CLOTH), 0.76f, 0, 0, 1};
    m[CLOTH2] = {colour(C_CLOTH2), 0.72f, 0, 0, 1};
    m[LEATHER] = {colour(C_LEATHER), 0.36f, 0, 0, 3};
    const int metalK = a.colours[C_METAL];
    m[METAL] = {colour(C_METAL), metalK == 0 ? 0.30f : 0.24f, 1, 0, 2};
    m[TRIM] = {colour(C_TRIM), a.colours[C_TRIM] == 5 ? 0.17f : 0.20f, 1, 0, 2};
    m[GLOW] = {colour(C_GLOW), 0.22f, 0, 4.2f, 0};
    m[HAIR] = {colour(C_HAIR), HAIR_ROUGHNESS, 0, 0, 9};
    if (sp == Species::Automaton) m[EYES] = {colour(C_EYES) * FURNACE_EYES, 0.1f, 0, 1.0f, 0};
    else if (sp == Species::Ratfolk) m[EYES] = hasCarvedHead(a) ? SlotMaterial{colour(C_EYES), 0.06f, 0, 0, 10} : SlotMaterial{colour(C_EYES) * 0.18f, 0.05f, 0, 0, 0};
    else m[EYES] = {colour(C_EYES), 0.06f, 0, 0, 10};
    if (a.prosthetic(P_FACE) == FACE_OCULARS) m[EYES] = {colour(C_GLOW), 0.1f, 0, 3.0f, 0};
    const Vec3 natural = sp == Species::Automaton ? m[SKIN].albedo * 0.55f : m[SKIN].albedo * Vec3{0.86f, 0.6f, 0.58f};
    m[LIPS] = {a.colours[C_LIPS] == 0 ? natural : colour(C_LIPS), 0.22f, 0, 0, sp == Species::Automaton ? 0 : 4};
    if (sp == Species::Ratfolk) m[LIPS] = {srgb(TOOTH_IVORY), 0.45f, 0, 0, 0};
    if (m[SKIN].detailLayer >= 0 && a.colours[C_LIPS] != 0) m[SKIN].lips = 0.85f, m[SKIN].lipColour = colour(C_LIPS);
    m[LASH] = {srgb({0.045f, 0.035f, 0.035f}), 0.45f, 0, 0, 9};
    if (hasHumanBody(sp)) m[LASH].detailLayer = 2;

    auto relief = [&](int slot, int layer, float tileMetres, float depth) {
        m[size_t(slot)].relief = layer;
        m[size_t(slot)].reliefScale = 1.0f / tileMetres;
        m[size_t(slot)].reliefDepth = depth;
    };
    for (int slot : {SKIN, FLESH, LIPS})
        if (m[size_t(slot)].type == 4) relief(slot, CM_PORES, 0.025f, 1.0f);
    if (m[SKIN].detailLayer >= 0) m[SKIN].reliefScale = 60.0f;
    if (sp == Species::Automaton) {
        relief(SKIN, CM_PLATE, 0.3f, a.colours[C_SKIN] >= 6 ? 0.7f : 1.0f);
        relief(FLESH, CM_RUBBER, 0.05f, 1.0f);
    }
    relief(HAIR, CM_HAIR, HAIR_RELIEF_TILE, HAIR_RELIEF_DEPTH);
    relief(CLOTH, CM_BROCADE, 0.11f, 0.64f);
    relief(CLOTH2, CM_CANVAS, 0.09f, 0.84f);
    relief(LEATHER, CM_QUILTED, 0.085f, 0.66f);
    relief(METAL, metalK == 0 ? CM_PLATE : CM_HAMMERED, 0.22f, 0.96f);
    relief(TRIM, CM_HAMMERED, 0.22f, 0.45f);
    // piece colours: only the garment and armour materials (skin, hair and eyes are the wearer's)
    for (CharSlot slot : {CLOTH, CLOTH2, LEATHER, METAL, TRIM, GLOW})
        for (int e = 0; e < EQ_ARMOUR_SLOTS; ++e)
            if (pieceAlbedo(a, EquipSlot(e), slot, m[slot].piece[size_t(e)])) m[slot].pieceMask = uint8_t(m[slot].pieceMask | 1 << e);
    if (a.beardColour) {
        m[HAIR].piece[BEARD_PIECE_TAG - 1] = srgb(paletteColour(C_HAIR, sp, a.beardColourIndex()));
        m[HAIR].pieceMask = uint8_t(m[HAIR].pieceMask | 1 << (BEARD_PIECE_TAG - 1));
    }
    return m;
}

namespace {
std::optional<Vec3> greatKatanaColour(const Appearance& a, uint8_t hand, CharSlot slot) {
    constexpr uint8_t MAIN_HAND = 1;
    if (a.weapon() != Weapon::GreatKatana || hand != MAIN_HAND) return {};
    if (slot == METAL) return Vec3{0.80f, 0.83f, 0.88f};
    if (slot == LEATHER) return Vec3{0.46f, 0.13f, 0.12f};
    return {};
}
}  // namespace

bool partAlbedo(const Appearance& a, uint8_t hand, CharSlot slot, Vec3& out) {
    std::optional<Vec3> colour = relicPartColour(a, hand, slot);
    if (!colour) colour = greatKatanaColour(a, hand, slot);
    if (colour) out = srgb(*colour);
    return colour.has_value();
}

bool pieceAlbedo(const Appearance& a, EquipSlot e, CharSlot slot, Vec3& out) {
    if (e >= EQ_ARMOUR_SLOTS || !a.equipment[e]) return false;
    const auto ch = pieceChannels(a.equipment[e]);
    for (int k = 0; k < PIECE_COLOURS; ++k)
        if (ch[size_t(k)] == slot && a.pieceColours[e][size_t(k)]) {
            out = srgb(paletteColour(colourOf(slot), a.species, a.pieceColours[e][size_t(k)] - 1));
            return true;
        }
    if (const std::optional<RelicLook> relic = relicIn(a, e))
        if (const std::optional<Vec3> colour = relicColour(*relic, slot)) return out = srgb(*colour), true;
    const std::optional<int> own = classSetColour(a.equipment[e], slot);
    if (!own) return false;
    out = srgb(paletteColour(slot == GLOW ? C_GLOW : colourOf(slot), a.species, *own));
    return true;
}

AugmentStats augmentStats(const Appearance& a) {
    AugmentStats st;
    switch (a.species) {
        case Species::Automaton: st.capacity = 14, st.maxHp = 25, st.moveSpeed = 0.95f; break;
        case Species::Ratfolk: st.capacity = 9, st.maxHp = -10, st.moveSpeed = 1.05f, st.dodgeCost = 0.9f; break;
        default: break;
    }
    for (int p = 0; p < P_COUNT; ++p) {
        const int m = a.prosthetic(ProstheticSlot(p));
        if (m == 0) continue;
        st.pressure += prostheticInfo(ProstheticSlot(p), m).pressure;
        switch (ProstheticSlot(p)) {
            case P_ARM_L:
            case P_ARM_R:
                if (m == 1) st.attackSpeed *= 1.08f;
                if (m == 2) st.damage *= 1.1f;
                if (m == 3) st.damage *= 1.18f, st.attackSpeed *= 0.94f;
                break;
            case P_LEG_L:
            case P_LEG_R:
                if (m == 1) st.moveSpeed *= 1.05f;
                if (m == 2) st.dodgeCost *= 0.85f;
                break;
            case P_FACE:
                if (m == FACE_MONOCLE) st.crit += 0.08f;
                if (m == FACE_OCULARS) st.crit += 0.05f, st.damage *= 1.04f;
                if (m == FACE_RESPIRATOR) st.staminaRegen *= 1.2f;
                if (m == FACE_IRON_JAW) st.damageTaken *= 0.95f;
                break;
            case P_EXTRA:
                if (m == EXTRA_CLAW) st.damage *= 1.06f;
                if (m == EXTRA_TAIL) st.maxStamina += 25, st.dodgeCost *= 0.9f;
                if (m == EXTRA_MANIPULATOR) st.attackSpeed *= 1.06f, st.crit += 0.03f;
                break;
            default: break;
        }
    }
    // equipment stacks on top (the boiler pack carries the former boiler heart's capacity and health)
    const ItemStats eq = equipmentStats(a);
    st.armor += eq.armor;
    st.maxHp += eq.maxHp, st.maxStamina += eq.maxStamina, st.crit += eq.crit;
    st.damage *= eq.damage, st.attackSpeed *= eq.attackSpeed, st.moveSpeed *= eq.moveSpeed, st.staminaRegen *= eq.staminaRegen;
    st.capacity += eq.capacity;
    if (st.overloaded()) st.staminaRegen *= 0.5f;
    return st;
}

}  // namespace game
