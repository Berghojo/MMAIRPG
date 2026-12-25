#include "game/ui/appearance_menu.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/civil_defs.hpp"

namespace game {
namespace {

constexpr std::array<Species, size_t(Species::Count)> SPECIES_ORDER{Species::Human, Species::Elf, Species::Dwarf, Species::Ratfolk,
                                                                    Species::Automaton};
constexpr std::array<const char*, size_t(Species::Count)> SPECIES_NAMES{"Mensch", "Elf", "Zwerg", "Rattenvolk", "Automat"};
constexpr float FIELD_HEIGHT = 46, FIELD_GAP = 5, OPTION_ROW_HEIGHT = 34, SWATCH_SIZE = 40, SWATCH_GAP = 8;
constexpr float FULL_DISTANCE = 3.3f, HEAD_DISTANCE = 0.8f, FULL_FOCUS = 0.92f, EYES_ABOVE_HEAD_JOINT = 0.07f;
constexpr float PITCH_LIMIT_DOWN = -0.15f, PITCH_LIMIT_UP = 0.55f;

template <typename Definition>
std::vector<int> offeredTo(const std::vector<Definition>& all, Species species) {
    std::vector<int> indices;
    for (int i = 0; i < int(all.size()); ++i)
        if (all[size_t(i)].species & 1 << int(species)) indices.push_back(i);
    return indices;
}

std::vector<int> facesOf(const CivilCatalog& catalog, Species species, Sex sex) {
    std::vector<int> indices;
    for (int i = 0; i < int(catalog.faces.size()); ++i)
        if (catalog.faces[size_t(i)].species == species && catalog.faces[size_t(i)].sex == sex) indices.push_back(i);
    return indices;
}

std::vector<int> catalogChoices(LookField field, const LookSubject& subject, const CivilCatalog& catalog) {
    const Species species = subject.look.species;
    switch (field) {
        case LookField::Face: return facesOf(catalog, species, subject.sex);
        case LookField::Head: return offeredTo(catalog.heads, species);
        case LookField::Hair: return offeredTo(catalog.hair, species);
        case LookField::Beard: return offeredTo(catalog.beards, species);
        default: return {};
    }
}

bool offersBald(const LookSubject& subject) { return hasHumanBody(subject.look.species) && subject.standard.hair() != Hair::Bald; }

bool offersShaven(const LookSubject& subject) { return subject.standard.facialHair() != FacialHair::None; }

int fixedOptions(LookField field, const LookSubject& subject) {
    switch (field) {
        case LookField::Face:
        case LookField::Head: return 1;
        case LookField::Hair: return offersBald(subject) ? 2 : 1;
        case LookField::Beard: return offersShaven(subject) ? 2 : 1;
        default: return 0;
    }
}

int positionOf(const std::vector<int>& indices, int catalogNumber) {
    const auto found = std::find(indices.begin(), indices.end(), catalogNumber - 1);
    return catalogNumber && found != indices.end() ? int(found - indices.begin()) : -1;
}

uint8_t chosenNumber(const std::vector<int>& indices, int position) {
    return position >= 0 && position < int(indices.size()) ? uint8_t(indices[size_t(position)] + 1) : uint8_t(0);
}

uint8_t legacyStyle(const Appearance& look, StyleCategory category) { return look.styles[size_t(category)]; }

void chooseHair(int option, LookSubject& subject, const CivilCatalog& catalog) {
    const std::vector<int> choices = catalogChoices(LookField::Hair, subject, catalog);
    const int first = fixedOptions(LookField::Hair, subject);
    uint8_t& style = subject.look.styles[size_t(StyleCategory::Hair)];
    subject.look.hairStyle = chosenNumber(choices, option - first);
    if (const HairstyleDefinition* hair = catalog.hairstyle(subject.look.hairStyle - 1)) style = uint8_t(hair->fallback);
    else if (option == 1 && offersBald(subject)) style = uint8_t(Hair::Bald);
    else style = legacyStyle(subject.standard, StyleCategory::Hair);
}

void chooseBeard(int option, LookSubject& subject, const CivilCatalog& catalog) {
    const std::vector<int> choices = catalogChoices(LookField::Beard, subject, catalog);
    uint8_t& style = subject.look.styles[size_t(StyleCategory::FacialHair)];
    subject.look.beardStyle = chosenNumber(choices, option - fixedOptions(LookField::Beard, subject));
    if (const FacialHairDefinition* beard = catalog.facialHair(subject.look.beardStyle - 1)) style = uint8_t(beard->fallback);
    else if (option == 1) style = uint8_t(FacialHair::None);
    else style = legacyStyle(subject.standard, StyleCategory::FacialHair);
}

int styleSelection(LookField field, const LookSubject& subject, const CivilCatalog& catalog, int catalogNumber) {
    const int position = positionOf(catalogChoices(field, subject, catalog), catalogNumber);
    return position < 0 ? -1 : position + fixedOptions(field, subject);
}

int hairSelection(const LookSubject& subject, const CivilCatalog& catalog) {
    const int chosen = styleSelection(LookField::Hair, subject, catalog, subject.look.hairStyle);
    if (chosen >= 0) return chosen;
    const bool shaved = offersBald(subject) && subject.look.hair() == Hair::Bald;
    return shaved ? 1 : 0;
}

int beardSelection(const LookSubject& subject, const CivilCatalog& catalog) {
    const int chosen = styleSelection(LookField::Beard, subject, catalog, subject.look.beardStyle);
    if (chosen >= 0) return chosen;
    const bool shaved = offersShaven(subject) && subject.look.facialHair() == FacialHair::None;
    return shaved ? 1 : 0;
}

std::string catalogName(LookField field, int index, const CivilCatalog& catalog) {
    switch (field) {
        case LookField::Face: return catalog.faces[size_t(index)].name;
        case LookField::Head: return catalog.heads[size_t(index)].name;
        case LookField::Hair: return catalog.hair[size_t(index)].name;
        case LookField::Beard: return catalog.beards[size_t(index)].name;
        default: return {};
    }
}

}

std::vector<LookField> lookFields(Species species, Sex sex) {
    std::vector<LookField> fields{LookField::Species, LookField::Sex};
    if (species == Species::Automaton) {
        fields.insert(fields.end(), {LookField::Head, LookField::Skin, LookField::Glow});
    } else {
        fields.insert(fields.end(), {LookField::Face, LookField::Hair, LookField::HairColour});
        if (hasHumanBody(species) && sex == Sex::Male) fields.insert(fields.end(), {LookField::Beard, LookField::BeardColour});
        fields.insert(fields.end(), {LookField::Skin, LookField::Eyes});
    }
    fields.insert(fields.end(), {LookField::Headwear, LookField::Reset});
    return fields;
}

std::string lookFieldName(LookField field, Species species) {
    const bool rat = species == Species::Ratfolk;
    switch (field) {
        case LookField::Species: return "RASSE";
        case LookField::Sex: return "GESCHLECHT";
        case LookField::Face: return "GESICHT";
        case LookField::Head: return "KOPF";
        case LookField::Hair: return rat ? "MAEHNE" : "FRISUR";
        case LookField::HairColour: return rat ? "MAEHNENFARBE" : "HAARFARBE";
        case LookField::Beard: return "BART";
        case LookField::BeardColour: return "BARTFARBE";
        case LookField::Skin: return species == Species::Automaton ? "METALL-FINISH" : rat ? "FELLFARBE" : "HAUTTON";
        case LookField::Eyes: return "AUGENFARBE";
        case LookField::Glow: return "LEUCHTFARBE";
        case LookField::Headwear: return "KOPFBEDECKUNG";
        case LookField::Reset: return "ZURUECKSETZEN";
        case LookField::Count: break;
    }
    return {};
}

Species lookSpecies(int option) { return SPECIES_ORDER[size_t(std::clamp(option, 0, int(Species::Count) - 1))]; }

std::optional<ColourSlot> lookColourSlot(LookField field) {
    switch (field) {
        case LookField::HairColour:
        case LookField::BeardColour: return C_HAIR;
        case LookField::Skin: return C_SKIN;
        case LookField::Eyes: return C_EYES;
        case LookField::Glow: return C_GLOW;
        default: return std::nullopt;
    }
}

int lookOptionCount(LookField field, const LookSubject& subject, const CivilCatalog& catalog) {
    const Species species = subject.look.species;
    switch (field) {
        case LookField::Species: return int(Species::Count);
        case LookField::Sex:
        case LookField::Headwear: return 2;
        case LookField::Face:
        case LookField::Head:
        case LookField::Hair:
        case LookField::Beard: return fixedOptions(field, subject) + int(catalogChoices(field, subject, catalog).size());
        case LookField::BeardColour: return 1 + paletteSize(C_HAIR, species);
        case LookField::HairColour:
        case LookField::Skin:
        case LookField::Eyes:
        case LookField::Glow: return paletteSize(*lookColourSlot(field), species);
        case LookField::Reset:
        case LookField::Count: break;
    }
    return 0;
}

std::string lookOptionName(LookField field, int option, const LookSubject& subject, const CivilCatalog& catalog) {
    switch (field) {
        case LookField::Species: return SPECIES_NAMES[size_t(std::clamp(option, 0, int(Species::Count) - 1))];
        case LookField::Sex: return option == 0 ? "Weiblich" : "Maennlich";
        case LookField::Headwear: return option == 0 ? "Ausgeblendet" : "Angezeigt";
        case LookField::Face:
        case LookField::Head:
        case LookField::Hair:
        case LookField::Beard: {
            const int first = fixedOptions(field, subject);
            if (option == 0) return "Standard";
            if (option < first) return field == LookField::Hair ? "Kahl" : "Ohne Bart";
            const std::vector<int> choices = catalogChoices(field, subject, catalog);
            return option - first < int(choices.size()) ? catalogName(field, choices[size_t(option - first)], catalog) : std::string();
        }
        case LookField::BeardColour: return option == 0 ? "Wie Haar" : "Farbe " + std::to_string(option);
        case LookField::HairColour:
        case LookField::Skin:
        case LookField::Eyes:
        case LookField::Glow: return "Farbe " + std::to_string(option + 1);
        case LookField::Reset: return "Klassenstandard";
        case LookField::Count: break;
    }
    return {};
}

int lookSelection(LookField field, const LookSubject& subject, const CivilCatalog& catalog) {
    const Appearance& look = subject.look;
    switch (field) {
        case LookField::Species:
            return int(std::find(SPECIES_ORDER.begin(), SPECIES_ORDER.end(), look.species) - SPECIES_ORDER.begin());
        case LookField::Sex: return subject.sex == Sex::Female ? 0 : 1;
        case LookField::Headwear: return subject.headwearShown ? 1 : 0;
        case LookField::Face: return std::max(0, styleSelection(field, subject, catalog, look.face));
        case LookField::Head: return std::max(0, styleSelection(field, subject, catalog, look.mechanicalHead));
        case LookField::Hair: return hairSelection(subject, catalog);
        case LookField::Beard: return beardSelection(subject, catalog);
        case LookField::BeardColour: return look.beardColour;
        case LookField::HairColour:
        case LookField::Skin:
        case LookField::Eyes:
        case LookField::Glow: return look.colours[*lookColourSlot(field)];
        case LookField::Reset:
        case LookField::Count: break;
    }
    return 0;
}

int lookSwatchColour(LookField field, int option, const Appearance& look) {
    if (field != LookField::BeardColour) return option;
    return option == 0 ? look.colours[C_HAIR] : option - 1;
}

void chooseLook(LookField field, int option, LookSubject& subject, const CivilCatalog& catalog) {
    Appearance& look = subject.look;
    if (option < 0 || option >= lookOptionCount(field, subject, catalog)) return;
    switch (field) {
        case LookField::Face:
            look.face = chosenNumber(catalogChoices(field, subject, catalog), option - fixedOptions(field, subject));
            break;
        case LookField::Head:
            look.mechanicalHead = chosenNumber(catalogChoices(field, subject, catalog), option - fixedOptions(field, subject));
            break;
        case LookField::Hair: chooseHair(option, subject, catalog); break;
        case LookField::Beard: chooseBeard(option, subject, catalog); break;
        case LookField::BeardColour: look.beardColour = uint8_t(option); break;
        case LookField::HairColour:
        case LookField::Skin:
        case LookField::Eyes:
        case LookField::Glow: look.colours[*lookColourSlot(field)] = uint8_t(option); break;
        default: break;
    }
}

void AppearanceMenu::open() {
    open_ = true;
    inOptions_ = false;
}

void AppearanceMenu::keepFieldInRange(const std::vector<LookField>& fields) { field_ = std::clamp(field_, 0, int(fields.size()) - 1); }

LookField AppearanceMenu::current(const std::vector<LookField>& fields) const {
    return fields[size_t(std::clamp(field_, 0, int(fields.size()) - 1))];
}

std::optional<LookChoice> AppearanceMenu::pressInOptions(HeroKey key, LookField field, int selected, int options, int columns) {
    if (options <= 0) {
        inOptions_ = false;
        return std::nullopt;
    }
    const bool grid = columns > 1;
    const auto choose = [&](int option) { return std::optional<LookChoice>(LookChoice{field, option}); };
    switch (key) {
        case HeroKey::Up:
            if (!grid) return choose((selected + options - 1) % options);
            if (selected >= columns) return choose(selected - columns);
            return std::nullopt;
        case HeroKey::Down:
            if (!grid) return choose((selected + 1) % options);
            if (selected + columns < options) return choose(selected + columns);
            return std::nullopt;
        case HeroKey::Left:
            if (grid && selected % columns != 0) return choose(selected - 1);
            inOptions_ = false;
            return std::nullopt;
        case HeroKey::Right:
            if (grid) return choose((selected + 1) % options);
            return std::nullopt;
        case HeroKey::Confirm:
        case HeroKey::Clear: inOptions_ = false; return std::nullopt;
    }
    return std::nullopt;
}

std::optional<LookChoice> AppearanceMenu::press(HeroKey key, const std::vector<LookField>& fields, int selected, int options,
                                                int columns) {
    if (!open_ || fields.empty()) return std::nullopt;
    keepFieldInRange(fields);
    const LookField field = current(fields);
    if (inOptions_) return pressInOptions(key, field, selected, options, columns);
    const int count = int(fields.size());
    switch (key) {
        case HeroKey::Up: field_ = (field_ + count - 1) % count; return std::nullopt;
        case HeroKey::Down: field_ = (field_ + 1) % count; return std::nullopt;
        case HeroKey::Right:
            inOptions_ = field != LookField::Reset;
            return std::nullopt;
        case HeroKey::Confirm:
            if (field == LookField::Reset) return LookChoice{field, 0};
            inOptions_ = true;
            return std::nullopt;
        default: return std::nullopt;
    }
}

void AppearanceMenu::clickField(int field, const std::vector<LookField>& fields) {
    if (!open_ || field < 0 || field >= int(fields.size())) return;
    field_ = field;
    inOptions_ = false;
}

std::optional<LookChoice> AppearanceMenu::clickOption(int option, const std::vector<LookField>& fields) {
    if (!open_ || fields.empty() || option < 0) return std::nullopt;
    keepFieldInRange(fields);
    inOptions_ = current(fields) != LookField::Reset;
    return LookChoice{current(fields), option};
}

HeroBox LookLayout::swatch(int option) const {
    const float step = swatchSize + swatchGap;
    return {options.x + float(option % swatchColumns) * step, options.y + float(option / swatchColumns) * step, swatchSize, swatchSize};
}

LookLayout lookLayout(const HeroLayout& layout, float unit, int fieldCount) {
    LookLayout out;
    const float top = layout.slots[0].y, bottom = layout.footer.y, gap = FIELD_GAP * unit;
    const float fieldH = std::min(FIELD_HEIGHT * unit, (bottom - top) / float(std::max(1, fieldCount)) - gap);
    for (int i = 0; i < std::min(fieldCount, LOOK_FIELDS); ++i)
        out.fields[size_t(i)] = {layout.slots[0].x, top + float(i) * (fieldH + gap), layout.slots[0].w, fieldH};
    out.options = layout.list;
    out.optionRowH = OPTION_ROW_HEIGHT * unit;
    out.swatchSize = SWATCH_SIZE * unit;
    out.swatchGap = SWATCH_GAP * unit;
    out.swatchColumns = std::max(1, int((layout.list.w + out.swatchGap) / (out.swatchSize + out.swatchGap)));
    return out;
}

int lookColumns(LookField field, const LookLayout& layout) { return lookColourSlot(field) ? layout.swatchColumns : 1; }

void PreviewView::tilt(float radians) { pitch = std::clamp(pitch + radians, PITCH_LIMIT_DOWN, PITCH_LIMIT_UP); }

void PreviewView::zoomBy(float amount) { zoom = std::clamp(zoom + amount, 0.0f, 1.0f); }

float PreviewView::distance() const { return FULL_DISTANCE + (HEAD_DISTANCE - FULL_DISTANCE) * zoom; }

mm::Vec3 PreviewView::focus(const mm::Vec3& feet, const mm::Vec3& head, float height) const {
    const mm::Vec3 body = feet + mm::Vec3{0, FULL_FOCUS * height, 0};
    const mm::Vec3 face = head + mm::Vec3{0, EYES_ABOVE_HEAD_JOINT * height, 0};
    return body + (face - body) * zoom;
}

}
