#pragma once
#include <string>
#include <vector>

#include "engine/core/json.hpp"
#include "engine/core/vecmath.hpp"
#include "engine/render/effect_shape.hpp"
#include "engine/render/ground_lane.hpp"
#include "game/content/district_defs.hpp"

namespace game {

struct Span {
    float from = 1, to = 1;
    float at(float share) const { return from + (to - from) * share; }
};

enum class LayerPlace : uint8_t { Middle, Circle, Area, Beam, Rim };
enum class LayerTone : uint8_t { Main, Ember, Smoke, Dust };
constexpr mm::Vec3 STREET_DUST{0.46f, 0.41f, 0.35f};

struct EffectLayer {
    mm::EffectKind kind = mm::EffectKind::Orb;
    mm::Element element = mm::Element::Fire;
    LayerPlace place = LayerPlace::Middle;
    LayerTone tone = LayerTone::Main;
    int count = 1;
    float reach = 0.7f, gap = 0, lift = 0, climb = 0, lean = 0, delay = 0, period = 0, alpha = 1, turns = 1, drift = 0, heat = 0;
    Span size, height, time{0, 1};
};

enum class CarrierWay : uint8_t { None, Falls, Thrown, Passes, Doubles };

struct StrikeCarrier {
    CarrierWay way = CarrierWay::None;
    std::string model;
    float scale = 1, height = 60, lead = 1.2f, spin = 2, speed = 24;
    bool glows = false, smokes = false;
};

struct StrikeSparks {
    int glowing = 0, chips = 0, dust = 0;
    float speed = 10, size = 1;
};

/** Pieces that break out of the ground along the struck area and sink back into it. */
struct StrikeGrowth {
    std::string model;
    float gap = 6, scale = 1, seconds = 3;
};

struct StrikeLook {
    std::string attack, source;
    mm::GroundFigure floor = mm::GroundFigure::None, disc = mm::GroundFigure::None;
    StrikeGrowth growth;
    std::vector<EffectLayer> gather, impact, standing;
    StrikeCarrier carrier;
    StrikeSparks sparks;
};

struct TitanLook {
    mm::Element element = mm::Element::Fire;
    mm::Vec3 main{1, 1, 1}, ember{1, 1, 1}, smoke{0.4f, 0.4f, 0.4f};
    std::vector<StrikeLook> strikes;
    const StrikeLook* find(const std::string& attack) const;
    const mm::Vec3& tone(LayerTone tone) const { return tone == LayerTone::Main ? main : tone == LayerTone::Ember ? ember : tone == LayerTone::Dust ? STREET_DUST : smoke; }
};

TitanLook readTitanLook(const mm::JsonVal& root, const std::string& where, const ColossalDef& titan, std::vector<std::string>& problems);
TitanLook loadTitanLook(const std::string& directory, const ColossalDef& titan, std::vector<std::string>& problems);
TitanLook loadFoeLook(const std::string& directory, const std::string& faction, std::vector<std::string>& problems);
/** Any ability without a picture of its own falls back to the one of its shape. */
constexpr const char* FOE_STRIKES[] = {"kreis", "ring", "kegel"};
StrikeSparks readStrikeSparks(const JsonReader& r);
void readLayerTones(const JsonReader& r, TitanLook& look);
bool readEffectLayers(const mm::JsonVal* list, mm::Element element, const std::string& where, std::vector<EffectLayer>& out, std::vector<std::string>& problems);

struct StrikeArea {
    enum Form : uint8_t { Disc, Ring, Beam } form = Disc;
    int attack = -1, echo = 0, caster = -1, ability = -1;
    bool fans = false;  // a beam that starts at a point and widens
    mm::Vec2 centre;
    float radius = 5, inner = 0, yaw = 0, width = 2, bend = 0;
    float left = 0, whole = 1, arming = 0;

    float unit() const;
    float middle() const { return form == Ring ? 0.5f * (radius + inner) : radius; }
    bool lasting() const { return arming > 0; }
    bool stands() const { return lasting() && whole - left >= arming; }
    bool sameAs(const StrikeArea& other) const;
};

struct StrikeSpot {
    mm::Vec3 at;
    mm::Vec2 out;
};

constexpr int MOST_LAYER_ITEMS = 40;
int itemsOf(const EffectLayer& layer, const StrikeArea& area);
float unitOf(const EffectLayer& layer, const StrikeArea& area);
StrikeSpot spotOf(const EffectLayer& layer, const StrikeArea& area, int item, int items);
struct LayerMoment {
    float age = 0, seed = 0, strength = 1;
    bool standing = false;
};
void appendLayer(const EffectLayer& layer, const TitanLook& look, const StrikeSpot* spots, int items, float unit, const LayerMoment& now, std::vector<mm::EffectShape>& out);
float lastingSeconds(const std::vector<EffectLayer>& layers);
constexpr float GROWTH_RISES = 0.35f, GROWTH_SINKS = 0.9f;
float grownShare(float age, float seconds);
constexpr float DOUBLE_LINGERS = 1.1f;
float lingersFor(const StrikeCarrier& carrier);
float shownShare(const StrikeCarrier& carrier, float left);
mm::Vec2 passingWay(mm::Vec3 to);
mm::Vec3 carrierAt(const StrikeCarrier& carrier, mm::Vec3 from, mm::Vec3 to, float left);

class StrikeWatch {
public:
    static constexpr float LATEST = 0.25f;
    std::vector<StrikeArea> landed(const std::vector<StrikeArea>& now);
    void forget() { before_.clear(); }

private:
    std::vector<StrikeArea> before_;
};

}
