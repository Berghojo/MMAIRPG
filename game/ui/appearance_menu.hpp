#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/appearance.hpp"
#include "game/sim/party.hpp"
#include "game/ui/hero_menu.hpp"

namespace game {

struct CivilCatalog;

enum class LookField : uint8_t { Species, Sex, Face, Head, Hair, HairColour, Beard, BeardColour, Skin, Eyes, Glow, Headwear, Reset, Count };
constexpr int LOOK_FIELDS = int(LookField::Count);

struct LookSubject {
    Appearance look;
    Appearance standard;
    Sex sex = Sex::Female;
    bool headwearShown = false;
};

std::vector<LookField> lookFields(Species species, Sex sex);
std::string lookFieldName(LookField field, Species species);
Species lookSpecies(int option);
int lookOptionCount(LookField field, const LookSubject& subject, const CivilCatalog& catalog);
std::string lookOptionName(LookField field, int option, const LookSubject& subject, const CivilCatalog& catalog);
int lookSelection(LookField field, const LookSubject& subject, const CivilCatalog& catalog);
std::optional<ColourSlot> lookColourSlot(LookField field);
int lookSwatchColour(LookField field, int option, const Appearance& look);
void chooseLook(LookField field, int option, LookSubject& subject, const CivilCatalog& catalog);

struct LookChoice {
    LookField field = LookField::Species;
    int option = 0;
};

class AppearanceMenu {
public:
    bool isOpen() const { return open_; }
    void open();
    void close() { open_ = false; }

    bool inOptions() const { return inOptions_; }
    int field() const { return field_; }
    LookField current(const std::vector<LookField>& fields) const;

    std::optional<LookChoice> press(HeroKey key, const std::vector<LookField>& fields, int selected, int options, int columns);
    void clickField(int field, const std::vector<LookField>& fields);
    std::optional<LookChoice> clickOption(int option, const std::vector<LookField>& fields);
    void keepFieldInRange(const std::vector<LookField>& fields);

private:
    std::optional<LookChoice> pressInOptions(HeroKey key, LookField field, int selected, int options, int columns);

    bool open_ = false;
    bool inOptions_ = false;
    int field_ = 0;
};

struct LookLayout {
    std::array<HeroBox, LOOK_FIELDS> fields{};
    HeroBox options;
    float optionRowH = 0, swatchSize = 0, swatchGap = 0;
    int swatchColumns = 1;
    HeroBox optionRow(int option) const { return {options.x, options.y + float(option) * optionRowH, options.w, optionRowH}; }
    HeroBox swatch(int option) const;
};

LookLayout lookLayout(const HeroLayout& layout, float unit, int fieldCount);
int lookColumns(LookField field, const LookLayout& layout);

struct PreviewView {
    float turn = 0.35f, pitch = 0.06f, zoom = 0;

    void rotate(float radians) { turn += radians; }
    void tilt(float radians);
    void zoomBy(float amount);
    float distance() const;
    mm::Vec3 focus(const mm::Vec3& feet, const mm::Vec3& head, float height) const;
};

}
