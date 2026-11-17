#include "game/content/appearance.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/content/humanhair.hpp"
#include "game/content/materials.hpp"

namespace game {
using namespace mm;

namespace {
constexpr uint8_t H = 1 << int(Species::Human), A = 1 << int(Species::Automaton), R = 1 << int(Species::Ratfolk);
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
};

struct Swatch {
    float r, g, b;
};
// sRGB palettes. Steam-age city: soot, oil and brass, with dyed accents and chemical glow.
constexpr Swatch SKIN_HUMAN[] = {{0.93f, 0.77f, 0.67f}, {0.86f, 0.67f, 0.55f}, {0.8f, 0.6f, 0.47f}, {0.74f, 0.53f, 0.4f},
                                 {0.66f, 0.5f, 0.36f},  {0.6f, 0.42f, 0.3f},   {0.5f, 0.34f, 0.23f}, {0.4f, 0.26f, 0.17f},
                                 {0.3f, 0.19f, 0.13f},  {0.22f, 0.14f, 0.1f},  {0.7f, 0.68f, 0.63f}, {0.55f, 0.58f, 0.55f}};
constexpr Swatch FUR[] = {{0.4f, 0.36f, 0.32f}, {0.13f, 0.12f, 0.11f}, {0.86f, 0.84f, 0.79f}, {0.66f, 0.55f, 0.4f}, {0.5f, 0.3f, 0.18f},
                          {0.36f, 0.38f, 0.4f}, {0.78f, 0.7f, 0.56f},  {0.25f, 0.18f, 0.13f}};
constexpr Swatch PLATING[] = {{0.78f, 0.6f, 0.3f},  {0.75f, 0.45f, 0.32f}, {0.2f, 0.2f, 0.21f},  {0.38f, 0.4f, 0.43f},
                              {0.62f, 0.63f, 0.65f}, {0.35f, 0.55f, 0.48f}, {0.5f, 0.12f, 0.1f}, {0.8f, 0.76f, 0.66f}};
constexpr Swatch SW_EYES[] = {{0.42f, 0.5f, 0.58f}, {0.24f, 0.4f, 0.62f}, {0.3f, 0.5f, 0.3f}, {0.45f, 0.4f, 0.22f}, {0.35f, 0.22f, 0.12f},
                           {0.16f, 0.1f, 0.07f}, {0.75f, 0.5f, 0.15f}, {0.45f, 0.3f, 0.6f}, {0.7f, 0.82f, 0.88f}, {0.65f, 0.12f, 0.1f}};
constexpr Swatch SW_HAIR[] = {{0.06f, 0.05f, 0.05f}, {0.16f, 0.1f, 0.07f}, {0.28f, 0.18f, 0.11f}, {0.38f, 0.22f, 0.12f}, {0.45f, 0.17f, 0.08f},
                           {0.6f, 0.25f, 0.1f},   {0.36f, 0.15f, 0.06f}, {0.55f, 0.42f, 0.25f}, {0.75f, 0.6f, 0.36f}, {0.88f, 0.84f, 0.72f},
                           {0.5f, 0.5f, 0.5f},    {0.86f, 0.87f, 0.9f},  {0.1f, 0.55f, 0.55f},  {0.45f, 0.2f, 0.65f},  {0.7f, 0.08f, 0.12f}};
constexpr Swatch SW_CLOTH[] = {{0.08f, 0.08f, 0.09f}, {0.2f, 0.2f, 0.21f},   {0.3f, 0.34f, 0.38f}, {0.12f, 0.16f, 0.3f},
                            {0.2f, 0.18f, 0.42f},  {0.1f, 0.35f, 0.38f},  {0.13f, 0.28f, 0.17f}, {0.33f, 0.34f, 0.18f},
                            {0.62f, 0.5f, 0.18f},  {0.6f, 0.4f, 0.2f},    {0.5f, 0.24f, 0.12f}, {0.36f, 0.08f, 0.08f},
                            {0.56f, 0.1f, 0.08f},  {0.32f, 0.14f, 0.28f}, {0.82f, 0.79f, 0.7f}, {0.66f, 0.6f, 0.47f}};
constexpr Swatch SW_LEATHER[] = {{0.1f, 0.09f, 0.09f}, {0.2f, 0.13f, 0.09f}, {0.33f, 0.22f, 0.14f}, {0.52f, 0.36f, 0.22f},
                              {0.3f, 0.1f, 0.08f},  {0.27f, 0.27f, 0.17f}, {0.3f, 0.3f, 0.3f},   {0.75f, 0.7f, 0.62f}};
constexpr Swatch SW_METAL[] = {{0.22f, 0.22f, 0.23f}, {0.38f, 0.4f, 0.43f}, {0.62f, 0.63f, 0.65f}, {0.45f, 0.35f, 0.24f}, {0.75f, 0.45f, 0.32f},
                            {0.42f, 0.3f, 0.2f}};
constexpr Swatch SW_TRIM[] = {{0.85f, 0.65f, 0.32f}, {0.95f, 0.78f, 0.4f}, {0.8f, 0.5f, 0.35f}, {0.85f, 0.86f, 0.88f}, {0.6f, 0.45f, 0.25f},
                           {0.15f, 0.15f, 0.17f}};
// lip tint; entry 0 = natural (derived from the skin)
constexpr Swatch SW_LIPS[] = {{0, 0, 0},           {0.7f, 0.45f, 0.42f}, {0.85f, 0.42f, 0.36f}, {0.72f, 0.12f, 0.12f},
                              {0.52f, 0.06f, 0.1f}, {0.55f, 0.15f, 0.32f}, {0.36f, 0.1f, 0.22f}, {0.16f, 0.08f, 0.09f}};
constexpr Swatch SW_GLOW[] = {{1.0f, 0.55f, 0.15f}, {1.0f, 0.85f, 0.6f}, {0.4f, 1.0f, 0.45f}, {0.35f, 0.75f, 1.0f}, {1.0f, 0.2f, 0.15f},
                           {0.7f, 0.35f, 1.0f},  {0.2f, 1.0f, 0.9f},  {1.0f, 0.3f, 0.7f}};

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
Vec3 lin(Vec3 c) { return {std::pow(c.x, 2.2f), std::pow(c.y, 2.2f), std::pow(c.z, 2.2f)}; }

constexpr const char* STYLE_CATEGORY[] = {"FRISUR", "BART", "KOPFBEDECKUNG", "OBERTEIL", "BEINKLEID", "SCHUHE",
                                          "HAENDE", "SCHULTERN", "RUECKEN", "WAFFE", "NEBENHAND"};
constexpr const char* HAIR_N[] = {"KAHL", "KURZ", "ZURUECKGEKAEMMT", "IROKESE", "LANG", "ZOPF", "HAARKNOTEN", "DUTT"};
constexpr const char* BEARD_N[] = {"KEINER", "KOTELETTEN", "VOLLBART", "SPITZBART", "SCHNURRBART"};
constexpr const char* HEAD_N[] = {"KEINE", "SCHUTZBRILLE", "ZYLINDER", "MELONE", "SCHIEBERMUETZE", "KAPUZE", "ATEMMASKE", "EISENHELM"};
constexpr const char* TORSO_N[] = {"KEINES", "HEMD", "WESTE", "MANTEL", "JACKE", "SCHUERZE", "PANZERROCK", "ROBE", "LUMPEN", "KORSETT"};
constexpr const char* LEGS_N[] = {"KEINE", "HOSE", "KNIEBUNDHOSE", "ROCK", "LEGGINGS"};
constexpr const char* FEET_N[] = {"BARFUSS", "STIEFEL", "ARBEITSSTIEFEL", "OVERKNEESTIEFEL"};
constexpr const char* HANDS_N[] = {"KEINE", "HANDSCHUHE", "PANZERHANDSCHUHE"};
constexpr const char* SHOULDER_N[] = {"KEINE", "SCHULTERPLATTE", "SCHULTERPLATTEN", "UMHANG"};
constexpr const char* BACK_N[] = {"NICHTS", "DRUCKKESSEL", "SCHAL"};
constexpr const char* WEAPON_N[] = {"KEINE", "SAEBEL", "HACKMESSER", "DAMPFHAMMER", "LATERNENSTAB"};
constexpr const char* OFFHAND_N[] = {"NICHTS", "SCHUTZSCHILD", "HACKMESSER"};
constexpr int STYLE_COUNT[] = {int(Hair::Count),     int(FacialHair::Count), int(Headwear::Count), int(Torso::Count),
                               int(Legwear::Count),  int(Footwear::Count),   int(Handwear::Count), int(Shoulders::Count),
                               int(Back::Count),     int(Weapon::Count),     int(Offhand::Count)};
const char* const* STYLE_NAMES[] = {HAIR_N, BEARD_N, HEAD_N, TORSO_N, LEGS_N, FEET_N, HANDS_N, SHOULDER_N, BACK_N, WEAPON_N, OFFHAND_N};

constexpr const char* PROSTHETIC_SLOT_N[] = {"LINKER ARM", "RECHTER ARM", "LINKES BEIN", "RECHTES BEIN", "AUGEN", "KIEFER", "WIRBELSAEULE", "KERN"};

// model 0 is the natural part
constexpr ProstheticInfo ARM[] = {{"NATUERLICH", "", 0},
                                  {"UHRWERKARM", "ANGRIFFSTEMPO +8 %", 2},
                                  {"KOLBENARM", "SCHADEN +10 %", 3},
                                  {"DAMPFHAMMERFAUST", "SCHADEN +18 %, TEMPO -6 %", 4}};
constexpr ProstheticInfo LEG[] = {{"NATUERLICH", "", 0}, {"FEDERBEIN", "LAUFTEMPO +5 %", 2}, {"HYDRAULIKBEIN", "AUSWEICHEN -15 % AUSDAUER", 2}};
constexpr ProstheticInfo EYE[] = {{"NATUERLICH", "", 0}, {"MESSINGMONOKEL", "KRITISCH +8 %", 1}, {"PHOSPHOR-OKULARE", "KRITISCH +5 %, SCHADEN +4 %", 2}};
constexpr ProstheticInfo JAW[] = {{"NATUERLICH", "", 0}, {"ATEMREGLER", "AUSDAUER-REGENERATION +20 %", 1}, {"EISENKIEFER", "ERLITTENER SCHADEN -5 %", 1}};
constexpr ProstheticInfo SPINE[] = {{"NATUERLICH", "", 0}, {"DRUCKWIRBELSAEULE", "AUSDAUER +25, AUSWEICHEN -10 %", 3}};
constexpr ProstheticInfo CORE[] = {{"NATUERLICH", "", 0}, {"KESSELHERZ", "DRUCK +6, LEBEN +20", 0}};

const ProstheticInfo* prostheticTable(ProstheticSlot s, int& n) {
    switch (s) {
        case P_ARM_L:
        case P_ARM_R: return n = 4, ARM;
        case P_LEG_L:
        case P_LEG_R: return n = 3, LEG;
        case P_EYES: return n = 3, EYE;
        case P_JAW: return n = 3, JAW;
        case P_SPINE: return n = 2, SPINE;
        case P_CORE: return n = 2, CORE;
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

const char* styleCategoryName(StyleCategory c) { return STYLE_CATEGORY[std::min<size_t>(size_t(c), size_t(StyleCategory::Count) - 1)]; }
int styleOptions(StyleCategory c) { return STYLE_COUNT[std::min<size_t>(size_t(c), size_t(StyleCategory::Count) - 1)]; }
const char* styleOptionName(StyleCategory c, int option) {
    const size_t k = std::min<size_t>(size_t(c), size_t(StyleCategory::Count) - 1);
    return STYLE_NAMES[k][std::clamp(option, 0, STYLE_COUNT[k] - 1)];
}

void Appearance::set(Slider k, float v01) { sliders[k] = uint8_t(std::lround(std::clamp(v01, 0.0f, 1.0f) * 255.0f)); }

float Appearance::heightScale() const {
    const float base = species == Species::Automaton ? 1.06f : species == Species::Ratfolk ? 0.92f : 1.0f;
    return base * (1.0f + 0.07f * c(SL_HEIGHT));
}

void Appearance::sanitize() {
    if (uint8_t(species) >= uint8_t(Species::Count)) species = Species::Human;
    for (int c = 0; c < C_COUNT; ++c) colours[size_t(c)] = uint8_t(std::min(int(colours[size_t(c)]), paletteSize(ColourSlot(c), species) - 1));
    for (size_t k = 0; k < styles.size(); ++k) styles[k] = uint8_t(std::min(int(styles[k]), STYLE_COUNT[k] - 1));
    for (int p = 0; p < P_COUNT; ++p) prosthetics[size_t(p)] = uint8_t(std::min(int(prosthetics[size_t(p)]), prostheticModels(ProstheticSlot(p)) - 1));
    if (species == Species::Automaton) {  // no hair on a boiler
        styles[size_t(StyleCategory::Hair)] = 0;
        styles[size_t(StyleCategory::FacialHair)] = 0;
    }
    if (species == Species::Ratfolk) styles[size_t(StyleCategory::FacialHair)] = 0;
}

std::vector<uint8_t> Appearance::encode() const {
    std::vector<uint8_t> out;
    out.push_back(1);  // version
    out.push_back(uint8_t(species));
    put(out, sliders.data(), sliders.size());
    put(out, colours.data(), colours.size());
    put(out, styles.data(), styles.size());
    put(out, prosthetics.data(), prosthetics.size());
    return out;
}

bool Appearance::decode(const std::vector<uint8_t>& bytes, Appearance& out) {
    if (bytes.size() < 2 || bytes[0] != 1) return false;
    Appearance a;
    a.species = Species(bytes[1]);
    size_t at = 2;
    if (!take(bytes, at, a.sliders.data(), a.sliders.size()) || !take(bytes, at, a.colours.data(), a.colours.size()) ||
        !take(bytes, at, a.styles.data(), a.styles.size()) || !take(bytes, at, a.prosthetics.data(), a.prosthetics.size()))
        return false;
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

uint64_t Appearance::hash() const {
    uint64_t h = 1469598103934665603ull;
    for (uint8_t b : encode()) h = (h ^ b) * 1099511628211ull;
    return h;
}

Appearance randomAppearance(Species s, uint32_t seed) {
    Rng rng(seed * 2654435761u + uint32_t(s) * 97u + 13u);
    Appearance a;
    a.species = s;
    for (int k = 0; k < SL_COUNT; ++k) {  // bell-shaped around the average, a few strong features
        const float spread = rng.chance(0.15) ? 0.5f : 0.22f;
        a.set(Slider(k), 0.5f + float(rng.range(-spread, spread) + rng.range(-spread, spread)) * 0.5f);
    }
    for (int c = 0; c < C_COUNT; ++c) a.colours[size_t(c)] = uint8_t(rng.nextU32() % uint32_t(paletteSize(ColourSlot(c), s)));
    auto pick = [&](StyleCategory c, std::initializer_list<int> options) {
        a.styles[size_t(c)] = uint8_t(*(options.begin() + rng.nextU32() % options.size()));
    };
    pick(StyleCategory::Hair, {1, 2, 3, 4, 5, 6, 7, 0});
    pick(StyleCategory::FacialHair, {0, 0, 1, 2, 3, 4});
    pick(StyleCategory::Headwear, {0, 0, 1, 2, 3, 4, 5, 6});
    pick(StyleCategory::Torso, {1, 2, 3, 4, 5, 6});
    pick(StyleCategory::Legwear, {1, 1, 2, 3});
    pick(StyleCategory::Footwear, {1, 2});
    pick(StyleCategory::Handwear, {0, 1, 1, 2});
    pick(StyleCategory::Shoulders, {0, 0, 1, 2, 3});
    pick(StyleCategory::Back, {0, 0, 1, 2});
    pick(StyleCategory::Weapon, {1, 2, 3, 4});
    pick(StyleCategory::Offhand, {0, 0, 1, 2});
    for (int p = 0; p < P_COUNT; ++p)  // a few augments, kept within the pressure capacity
        if (rng.chance(s == Species::Automaton ? 0.5 : 0.25)) {
            Appearance b = a;
            b.prosthetics[size_t(p)] = uint8_t(1 + rng.nextU32() % uint32_t(prostheticModels(ProstheticSlot(p)) - 1));
            if (!augmentStats(b).overloaded()) a = b;
        }
    a.sanitize();
    return a;
}

int presetCount(Species s) { return s == Species::Human ? 4 : 3; }

const char* presetName(Species s, int index) {
    static constexpr const char* HUMAN[] = {"KESSELFLICKER", "AGENTIN", "STRASSENDOKTOR", "VAGABUND"};
    static constexpr const char* AUTOMATON[] = {"WACHMODELL", "LAUFBURSCHE", "GIESSEREI-KOLOSS"};
    static constexpr const char* RAT[] = {"KANALSCHLEICHER", "APOTHEKERIN", "SCHROTTKOENIG"};
    const int i = std::clamp(index, 0, presetCount(s) - 1);
    return s == Species::Automaton ? AUTOMATON[i] : s == Species::Ratfolk ? RAT[i] : HUMAN[i];
}

Appearance presetAppearance(Species s, int index) {
    Appearance a;
    a.species = s;
    auto st = [&](StyleCategory c, int v) { a.styles[size_t(c)] = uint8_t(v); };
    auto col = [&](ColourSlot c, int v) { a.colours[c] = uint8_t(v); };
    auto sl = [&](Slider k, float v) { a.set(k, v); };
    const int i = std::clamp(index, 0, presetCount(s) - 1);
    if (s == Species::Human) {
        switch (i) {
            case 0:  // boiler mender: rolled sleeves, apron, piston arm
                sl(SL_MUSCLE, 0.7f), sl(SL_JAW, 0.65f), sl(SL_SHOULDERS, 0.62f), sl(SL_BUILD, 0.1f);
                st(StyleCategory::Hair, 1), st(StyleCategory::FacialHair, 1), st(StyleCategory::Headwear, 1), st(StyleCategory::Torso, 5);
                st(StyleCategory::Legwear, 1), st(StyleCategory::Footwear, 2), st(StyleCategory::Handwear, 1), st(StyleCategory::Weapon, 3);
                col(C_SKIN, 3), col(C_HAIR, 2), col(C_CLOTH, 2), col(C_CLOTH2, 15), col(C_LEATHER, 2), col(C_GLOW, 0), col(C_EYES, 4);
                a.prosthetics[P_ARM_R] = 2;
                break;
            case 1:  // agent: corset, leggings, thigh boots, short cape, ocular
                sl(SL_BUILD, 0.94f), sl(SL_HEIGHT, 0.6f), sl(SL_CHEEKBONES, 0.7f), sl(SL_EYE_TILT, 0.64f), sl(SL_LIP_UPPER, 0.6f), sl(SL_LASHES, 0.85f);
                sl(SL_WAIST, 0.32f), sl(SL_HIPS, 0.6f);
                col(C_LIPS, 3);
                st(StyleCategory::Hair, 7), st(StyleCategory::Torso, int(Torso::Corset)), st(StyleCategory::Legwear, int(Legwear::Leggings));
                st(StyleCategory::Footwear, int(Footwear::HighBoots));
                st(StyleCategory::Handwear, 1), st(StyleCategory::Weapon, 1), st(StyleCategory::Shoulders, 3);
                col(C_SKIN, 1), col(C_HAIR, 0), col(C_CLOTH, 0), col(C_CLOTH2, 12), col(C_LEATHER, 0), col(C_GLOW, 6), col(C_EYES, 2);
                a.prosthetics[P_EYES] = 2;
                break;
            case 2:  // street doctor: waistcoat, top hat, lantern staff
                sl(SL_BUILD, 0.35f), sl(SL_WEIGHT, 0.4f), sl(SL_AGE, 0.75f), sl(SL_NOSE_LENGTH, 0.7f), sl(SL_FACE_LENGTH, 0.65f);
                st(StyleCategory::Hair, 2), st(StyleCategory::FacialHair, 4), st(StyleCategory::Headwear, 2), st(StyleCategory::Torso, 2);
                st(StyleCategory::Legwear, 1), st(StyleCategory::Footwear, 1), st(StyleCategory::Weapon, 4);
                col(C_SKIN, 2), col(C_HAIR, 10), col(C_CLOTH, 11), col(C_CLOTH2, 14), col(C_LEATHER, 1), col(C_GLOW, 2), col(C_TRIM, 0);
                a.prosthetics[P_JAW] = 1;
                break;
            default:  // vagabond: hood, scarf, cleavers, spring leg
                sl(SL_BUILD, 0.6f), sl(SL_WEIGHT, 0.3f), sl(SL_FACE_WIDTH, 0.4f), sl(SL_EYE_SIZE, 0.6f);
                st(StyleCategory::Hair, 3), st(StyleCategory::Headwear, 0), st(StyleCategory::Torso, 4), st(StyleCategory::Legwear, 2);
                st(StyleCategory::Footwear, 1), st(StyleCategory::Back, 2), st(StyleCategory::Weapon, 2), st(StyleCategory::Offhand, 2);
                col(C_SKIN, 6), col(C_HAIR, 12), col(C_CLOTH, 10), col(C_CLOTH2, 5), col(C_LEATHER, 0), col(C_GLOW, 7), col(C_EYES, 6);
                a.prosthetics[P_LEG_L] = 1;
                break;
        }
    } else if (s == Species::Automaton) {
        switch (i) {
            case 0:  // watch model: gunmetal, riot shield, helmet
                sl(SL_MUSCLE, 0.75f), sl(SL_SHOULDERS, 0.7f), sl(SL_PLATING, 0.7f);
                st(StyleCategory::Headwear, 7), st(StyleCategory::Shoulders, 2), st(StyleCategory::Weapon, 1), st(StyleCategory::Offhand, 1);
                col(C_SKIN, 3), col(C_METAL, 0), col(C_TRIM, 0), col(C_GLOW, 3), col(C_CLOTH, 3);
                break;
            case 1:  // errand boy: slender brass, flat cap and scarf
                sl(SL_MUSCLE, 0.25f), sl(SL_WEIGHT, 0.3f), sl(SL_HEIGHT, 0.35f), sl(SL_EYE_SIZE, 0.7f), sl(SL_STACKS, 0.2f);
                st(StyleCategory::Headwear, 4), st(StyleCategory::Back, 2), st(StyleCategory::Torso, 2), st(StyleCategory::Weapon, 2);
                col(C_SKIN, 0), col(C_CLOTH, 12), col(C_CLOTH2, 9), col(C_GLOW, 0), col(C_TRIM, 2);
                break;
            default:  // foundry colossus: huge, boiler back, hammer
                sl(SL_MUSCLE, 1.0f), sl(SL_WEIGHT, 0.85f), sl(SL_HEIGHT, 0.85f), sl(SL_SHOULDERS, 0.9f), sl(SL_STACKS, 0.9f), sl(SL_HEAD, 0.3f);
                st(StyleCategory::Back, 1), st(StyleCategory::Weapon, 3), st(StyleCategory::Shoulders, 1);
                col(C_SKIN, 2), col(C_METAL, 0), col(C_TRIM, 4), col(C_GLOW, 0);
                a.prosthetics[P_ARM_R] = 3;
                break;
        }
    } else {
        switch (i) {
            case 0:  // sewer prowler: hood, rags, cleavers
                sl(SL_BUILD, 0.3f), sl(SL_WEIGHT, 0.25f), sl(SL_MUZZLE, 0.65f), sl(SL_TAIL, 0.7f);
                st(StyleCategory::Headwear, 5), st(StyleCategory::Torso, 8), st(StyleCategory::Legwear, 2), st(StyleCategory::Weapon, 2);
                st(StyleCategory::Offhand, 2), st(StyleCategory::Hair, 0);
                col(C_SKIN, 0), col(C_CLOTH, 7), col(C_CLOTH2, 1), col(C_LEATHER, 1), col(C_EYES, 5), col(C_GLOW, 2);
                break;
            case 1:  // apothecary: robe, goggles pushed up, monocle, lantern staff
                sl(SL_BUILD, 0.85f), sl(SL_EYE_SIZE, 0.65f), sl(SL_EAR_SIZE, 0.7f), sl(SL_LASHES, 0.8f), sl(SL_MUZZLE, 0.35f);
                a.prosthetics[P_EYES] = 1;
                st(StyleCategory::Headwear, 1), st(StyleCategory::Torso, 7), st(StyleCategory::Weapon, 4), st(StyleCategory::Hair, 0);
                st(StyleCategory::Footwear, 1);
                col(C_SKIN, 2), col(C_HAIR, 9), col(C_CLOTH, 14), col(C_CLOTH2, 6), col(C_LEATHER, 2), col(C_EYES, 5), col(C_GLOW, 2);
                break;
            default:  // scrap king: plated coat, crown-like goggles, both arms augmented
                sl(SL_MUSCLE, 0.75f), sl(SL_WEIGHT, 0.7f), sl(SL_MUZZLE, 0.4f), sl(SL_WHISKERS, 0.9f);
                st(StyleCategory::Headwear, 1), st(StyleCategory::Torso, 6), st(StyleCategory::Legwear, 1), st(StyleCategory::Footwear, 2);
                st(StyleCategory::Shoulders, 3), st(StyleCategory::Weapon, 3), st(StyleCategory::Hair, 3);
                col(C_SKIN, 1), col(C_HAIR, 14), col(C_CLOTH, 12), col(C_CLOTH2, 8), col(C_METAL, 4), col(C_GLOW, 4), col(C_EYES, 9);
                a.prosthetics[P_ARM_L] = 1;
                a.prosthetics[P_CORE] = 1;
                break;
        }
    }
    a.sanitize();
    return a;
}

std::array<SlotMaterial, SLOT_COUNT> slotMaterials(const Appearance& a) {
    std::array<SlotMaterial, SLOT_COUNT> m{};
    auto colour = [&](ColourSlot c) { return lin(paletteColour(c, a.species, a.colours[c])); };
    const Species sp = a.species;
    // body surface: skin, fur or plating
    if (sp == Species::Automaton) {
        const int k = a.colours[C_SKIN];
        const bool enamel = k >= 6, patina = k == 5;
        m[SKIN] = {colour(C_SKIN), enamel ? 0.32f : patina ? 0.7f : 0.42f, enamel ? 0.0f : patina ? 0.35f : 1.0f, 0, 2};
        m[FLESH] = {lin({0.09f, 0.085f, 0.08f}), 0.7f, 0, 0, 3};  // rubber hoses, joint boots
    } else if (sp == Species::Ratfolk) {
        m[SKIN] = {colour(C_SKIN), 0.8f, 0, 0, 11};               // fur
        m[FLESH] = {lin({0.8f, 0.56f, 0.54f}), 0.55f, 0, 0, 4};   // ears, paws, tail
    } else {
        m[SKIN] = {colour(C_SKIN), 0.5f, 0, 0, 4};
        m[FLESH] = m[SKIN];
        // the MakeHuman body samples the photo detail; brows in the hair colour, darker
        m[SKIN].detailLayer = a.s(SL_BUILD) >= 0.5f ? 0 : 1;
        m[SKIN].brows = 0.15f + 0.95f * a.s(SL_BROWS);
        m[SKIN].browColour = colour(C_HAIR) * 0.33f + lin({0.12f, 0.09f, 0.07f}) * 0.35f;  // fair hair still has visible brows
    }
    m[CLOTH] = {colour(C_CLOTH), 0.86f, 0, 0, 1};
    m[CLOTH2] = {colour(C_CLOTH2), 0.8f, 0, 0, 1};
    m[LEATHER] = {colour(C_LEATHER), 0.58f, 0, 0, 3};
    const int metalK = a.colours[C_METAL];
    m[METAL] = {colour(C_METAL), metalK == 0 ? 0.6f : 0.45f, 1, 0, 2};
    m[TRIM] = {colour(C_TRIM), a.colours[C_TRIM] == 5 ? 0.25f : 0.32f, 1, 0, 2};
    m[GLOW] = {colour(C_GLOW), 0.3f, 0, 3.5f, 0};
    m[HAIR] = {colour(C_HAIR), 0.5f, 0, 0, 9};
    if (const int layer = hairProxyLayer(a); layer >= 0) {  // MakeHuman hair cards (sculpted beards share the slot)
        m[HAIR].type = 12;
        m[HAIR].detailLayer = layer;
        m[HAIR].rough = hairProxyRoughness(a);
    }
    if (sp == Species::Automaton) m[EYES] = {colour(C_GLOW), 0.1f, 0, 4.0f, 0};               // lenses
    else if (sp == Species::Ratfolk) m[EYES] = {colour(C_EYES) * 0.18f, 0.05f, 0, 0, 0};      // glossy beads
    else m[EYES] = {colour(C_EYES), 0.15f, 0, 0, 10};
    if (a.prosthetic(P_EYES) == 2) m[EYES] = {colour(C_GLOW), 0.1f, 0, 3.0f, 0};              // ocular implants glow
    // lip tint (painted on an automaton's porcelain mask) and lashes / eyeliner
    const Vec3 natural = sp == Species::Automaton ? m[SKIN].albedo * 0.55f : m[SKIN].albedo * Vec3{0.86f, 0.6f, 0.58f};
    m[LIPS] = {a.colours[C_LIPS] == 0 ? natural : colour(C_LIPS), 0.33f, 0, 0, sp == Species::Automaton ? 0 : 4};
    if (m[SKIN].detailLayer >= 0 && a.colours[C_LIPS] != 0) m[SKIN].lips = 0.85f, m[SKIN].lipColour = colour(C_LIPS);
    m[LASH] = {lin({0.045f, 0.035f, 0.035f}), 0.45f, 0, 0, 9};
    if (sp == Species::Human) m[LASH].detailLayer = 2;  // MakeHuman lash cards: strands cut out of the detail texture

    // surface relief: real-world tile sizes (the recipes in materials.cpp count their elements per tile)
    auto relief = [&](int slot, int layer, float tileMetres, float depth) {
        m[size_t(slot)].relief = layer;
        m[size_t(slot)].reliefScale = 1.0f / tileMetres;
        m[size_t(slot)].reliefDepth = depth;
    };
    for (int slot : {SKIN, FLESH, LIPS})  // pores ~0.45 mm apart, furrow cells ~0.7 mm
        if (m[size_t(slot)].type == 4) relief(slot, CM_PORES, 0.025f, 1.0f);
    // the body UVs span ~1.5 m of skin per unit: 60 tiles per unit keep the pores at their real size
    if (m[SKIN].detailLayer >= 0) m[SKIN].reliefScale = 60.0f;
    if (sp == Species::Automaton) {
        relief(SKIN, CM_PLATE, 0.3f, a.colours[C_SKIN] >= 6 ? 0.7f : 1.0f);  // riveted panels ~15 x 7.5 cm; enamel hides some
        relief(FLESH, CM_RUBBER, 0.05f, 1.0f);
    }
    relief(CLOTH, CM_TWILL, 0.045f, 0.7f);     // 48 threads: ~0.9 mm (coat wool, drill)
    relief(CLOTH2, CM_CANVAS, 0.04f, 0.8f);    // 32 threads: ~1.25 mm (canvas, linen)
    relief(LEATHER, CM_LEATHER, 0.06f, 1.0f);  // pebbled grain ~1.4 mm
    relief(METAL, metalK >= 3 ? CM_HAMMERED : CM_BRUSHED, metalK >= 3 ? 0.1f : 0.12f, 1.0f);  // bronze, copper are beaten
    relief(TRIM, a.colours[C_TRIM] == 3 ? CM_BRUSHED : CM_HAMMERED, 0.1f, 1.0f);              // brass fittings: ~8 mm dents
    return m;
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
            case P_EYES:
                if (m == 1) st.crit += 0.08f;
                if (m == 2) st.crit += 0.05f, st.damage *= 1.04f;
                break;
            case P_JAW:
                if (m == 1) st.staminaRegen *= 1.2f;
                if (m == 2) st.damageTaken *= 0.95f;
                break;
            case P_SPINE: st.maxStamina += 25, st.dodgeCost *= 0.9f; break;
            case P_CORE: st.capacity += 6, st.maxHp += 20; break;
            default: break;
        }
    }
    if (st.overloaded()) st.staminaRegen *= 0.5f;
    return st;
}

}  // namespace game
