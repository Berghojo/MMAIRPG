#include "game/content/titan_effects.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

#include "game/content/json_reader.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float TURN = 6.2831853f, GOLDEN = 2.3999632f;
constexpr float LARGEST_UNIT = 18.0f, SAME_PLACE = 0.35f, LONGEST = 20.0f, STEADY_AGE = 0.4f;

const NameTable<EffectKind> FORMS{{"riss", EffectKind::GroundCrack}, {"welle", EffectKind::Shockwave},   {"kuppel", EffectKind::Dome},     {"saeule", EffectKind::Pillar},
                                  {"kugel", EffectKind::Orb},        {"zahnrad", EffectKind::GearRing}, {"wirbel", EffectKind::Spiral},   {"rauch", EffectKind::Smoke},
                                  {"stern", EffectKind::Star},       {"strahlen", EffectKind::Rays},    {"brand", EffectKind::Flare},     {"band", EffectKind::Orbit},
                                  {"ausbruch", EffectKind::Element}, {"glutboden", EffectKind::Magma},  {"flamme", EffectKind::Flame},    {"eis", EffectKind::IceSheet},
                                  {"strom", EffectKind::Stream},     {"blutlache", EffectKind::BloodPool}, {"lichtboden", EffectKind::HolyGround}, {"blitz", EffectKind::Bolt},
                                  {"siegel", EffectKind::GroundRune}, {"mond", EffectKind::MoonSeal}};
const NameTable<Element> ELEMENTS{{"sturm", Element::Storm}, {"feuer", Element::Fire},  {"natur", Element::Nature}, {"schatten", Element::Shadow}, {"frost", Element::Frost},     {"dampf", Element::Steam},
                                  {"beben", Element::Quake}, {"heilig", Element::Holy}, {"blut", Element::Blood},   {"licht", Element::Radiant},   {"technik", Element::Tech}, {"wind", Element::Wind}, {"wasser", Element::Water}};
const NameTable<LayerPlace> PLACES{{"mitte", LayerPlace::Middle}, {"kreis", LayerPlace::Circle}, {"flaeche", LayerPlace::Area}, {"strahl", LayerPlace::Beam}, {"umfang", LayerPlace::Rim}};
const NameTable<LayerTone> TONES{{"haupt", LayerTone::Main}, {"glut", LayerTone::Ember}, {"rauch", LayerTone::Smoke}, {"staub", LayerTone::Dust}};
const NameTable<GroundFigure> FIGURES{{"arkan", GroundFigure::Arcane}, {"druckwelle", GroundFigure::Shock}, {"zahnrad", GroundFigure::Gears}, {"wind", GroundFigure::Wind},
                                      {"wurzel", GroundFigure::Roots}, {"uhr", GroundFigure::Clock},       {"fenster", GroundFigure::Glass}, {"siegel", GroundFigure::Seal}};
constexpr float CARRIER_FADE = 0.7f;
const NameTable<CarrierWay> WAYS{{"fall", CarrierWay::Falls}, {"wurf", CarrierWay::Thrown}, {"ueberflug", CarrierWay::Passes}, {"abbild", CarrierWay::Doubles}};

float shareOf(float value) { return value - std::floor(value); }
float scatter(int item, float seed) { return shareOf(std::sin(float(item) * 12.9898f + seed * 78.233f) * 43758.547f); }
Vec2 heading(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }

bool upright(EffectKind kind) { return kind == EffectKind::Flame || kind == EffectKind::Bolt || kind == EffectKind::Stream || kind == EffectKind::Pillar; }

void readSpan(const JsonReader& r, const char* key, Span& out, float low, float high) {
    const JsonVal* v = r.json().get(key);
    if (!v) return;
    if (v->kind == JsonVal::Num) {
        out = {v->asFloat(), v->asFloat()};
    } else if (v->arr.size() == 2 && v->arr[0].kind == JsonVal::Num && v->arr[1].kind == JsonVal::Num) {
        out = {v->arr[0].asFloat(), v->arr[1].asFloat()};
    } else {
        return r.complain(std::string("'") + key + "' muss eine Zahl oder [von, bis] sein");
    }
    if (std::min(out.from, out.to) < low || std::max(out.from, out.to) > high) r.complain(std::string("'") + key + "' liegt ausserhalb der Grenzen");
}

EffectLayer readLayer(const JsonReader& r, Element element) {
    EffectLayer layer;
    layer.element = element;
    r.choice("form", layer.kind, FORMS, true);
    r.choice("element", layer.element, ELEMENTS);
    r.choice("ort", layer.place, PLACES);
    r.choice("farbe", layer.tone, TONES);
    r.whole("anzahl", layer.count, 1, MOST_LAYER_ITEMS);
    r.number("weite", layer.reach, 0, 3);
    r.number("abstand", layer.gap, 0, 10);
    r.number("hub", layer.lift, -20, 120);
    r.number("steigt", layer.climb, -60, 60);
    r.number("neigung", layer.lean, -3, 3);
    r.number("versatz", layer.delay, 0, 2);
    r.number("takt", layer.period, 0, 10);
    r.number("deckung", layer.alpha, 0, 1);
    r.number("windungen", layer.turns, -8, 8);
    r.number("treibt", layer.drift, -3, 3);
    r.number("hitze", layer.heat, 0, 1);
    if (layer.heat > 0 && layer.kind != EffectKind::Smoke) r.complain("'hitze' gibt es nur beim Rauch");
    readSpan(r, "groesse", layer.size, 0.001f, 30);
    readSpan(r, "hoehe", layer.height, 0.001f, 160);
    readSpan(r, "zeit", layer.time, 0, LONGEST);
    if (layer.time.to <= layer.time.from) r.complain("'zeit' muss [von, bis] mit bis > von sein");
    return layer;
}

StrikeCarrier readCarrier(const JsonReader& r) {
    StrikeCarrier c;
    r.choice("art", c.way, WAYS, true);
    c.model = r.text("modell", c.way != CarrierWay::Doubles);
    r.number("groesse", c.scale, 0.1f, 20);
    r.number("hoehe", c.height, 1, 200);
    r.number("vorlauf", c.lead, 0.1f, 4);
    r.number("drehung", c.spin, -20, 20);
    r.number("tempo", c.speed, 1, 80);
    r.flag("leuchtet", c.glows);
    r.flag("raucht", c.smokes);
    return c;
}

bool pieceOf(const ColossalDef& titan, const std::string& name) {
    return std::any_of(titan.figure.begin(), titan.figure.end(), [&](const FigurePiece& piece) { return piece.id == name; });
}

StrikeGrowth readGrowth(const JsonReader& r) {
    StrikeGrowth g;
    g.model = r.text("modell", true);
    r.number("abstand", g.gap, 1, 40);
    r.number("groesse", g.scale, 0.1f, 10);
    r.number("dauer", g.seconds, 1, 20);
    return g;
}

StrikeLook readStrikeLayers(const JsonVal& value, const std::string& name, Element element, const std::string& where, std::vector<std::string>& problems) {
    StrikeLook strike;
    strike.attack = name;
    readEffectLayers(value.get("sammeln"), element, where + ".sammeln", strike.gather, problems);
    readEffectLayers(value.get("einschlag"), element, where + ".einschlag", strike.impact, problems);
    readEffectLayers(value.get("dauer"), element, where + ".dauer", strike.standing, problems);
    if (const JsonVal* sparks = value.get("funken")) strike.sparks = readStrikeSparks(JsonReader(*sparks, where + ".funken", problems));
    return strike;
}

}

void readLayerTones(const JsonReader& r, TitanLook& look) {
    r.choice("element", look.element, ELEMENTS, true);
    r.colour("haupt", look.main);
    r.colour("glut", look.ember);
    r.colour("rauch", look.smoke);
}

StrikeSparks readStrikeSparks(const JsonReader& r) {
    StrikeSparks s;
    r.whole("glut", s.glowing, 0, 200);
    r.whole("splitter", s.chips, 0, 200);
    r.whole("staub", s.dust, 0, 80);
    r.number("tempo", s.speed, 0.5f, 60);
    r.number("groesse", s.size, 0.05f, 4);
    return s;
}

const StrikeLook* TitanLook::find(const std::string& attack) const {
    const auto found = std::find_if(strikes.begin(), strikes.end(), [&](const StrikeLook& strike) { return strike.attack == attack; });
    return found == strikes.end() ? nullptr : &*found;
}

bool readEffectLayers(const JsonVal* list, Element element, const std::string& where, std::vector<EffectLayer>& out, std::vector<std::string>& problems) {
    if (!list) return true;
    const size_t before = problems.size();
    for (size_t i = 0; i < list->arr.size(); ++i) out.push_back(readLayer(JsonReader(list->arr[i], where + "[" + std::to_string(i) + "]", problems), element));
    return problems.size() == before;
}

TitanLook readTitanLook(const JsonVal& root, const std::string& where, const ColossalDef& titan, std::vector<std::string>& problems) {
    TitanLook look;
    const JsonReader top(root, where, problems);
    readLayerTones(top, look);
    const JsonVal* strikes = root.get("angriffe");
    if (!strikes) {
        top.complain("'angriffe' fehlt");
        return look;
    }
    for (const auto& [name, value] : strikes->obj) {
        const std::string here = where + "." + name;
        const JsonReader r(value, here, problems);
        StrikeLook strike = readStrikeLayers(value, name, look.element, here, problems);
        strike.source = r.text("quelle");
        if (std::none_of(titan.attacks.begin(), titan.attacks.end(), [&](const ColossalAttackDef& a) { return a.id == name; })) r.complain("diesen Angriff gibt es nicht");
        if (!strike.source.empty() && !pieceOf(titan, strike.source)) r.complain("unbekannte Quelle '" + strike.source + "'");
        r.choice("boden", strike.floor, FIGURES);
        r.choice("scheibe", strike.disc, FIGURES);
        if (const JsonVal* growth = value.get("wuchs")) strike.growth = readGrowth(JsonReader(*growth, here + ".wuchs", problems));
        if (const JsonVal* carrier = value.get("geschoss")) strike.carrier = readCarrier(JsonReader(*carrier, here + ".geschoss", problems));
        look.strikes.push_back(std::move(strike));
    }
    return look;
}

TitanLook loadTitanLook(const std::string& directory, const ColossalDef& titan, std::vector<std::string>& problems) {
    const std::string path = directory + "/" + titan.id + ".json";
    JsonVal root;
    return readJsonFile(path, root, problems) ? readTitanLook(root, path, titan, problems) : TitanLook{};
}

TitanLook loadFoeLook(const std::string& directory, const std::string& faction, std::vector<std::string>& problems) {
    const std::string path = directory + "/" + faction + ".json";
    JsonVal root;
    TitanLook look;
    if (!readJsonFile(path, root, problems)) return look;
    readLayerTones(JsonReader(root, path, problems), look);
    for (const char* shape : FOE_STRIKES) {
        if (const JsonVal* value = root.get(shape)) look.strikes.push_back(readStrikeLayers(*value, shape, look.element, path + "." + shape, problems));
        else problems.push_back(path + ": '" + shape + "' fehlt");
    }
    if (const JsonVal* own = root.get("angriffe"))
        for (const auto& [ability, value] : own->obj) look.strikes.push_back(readStrikeLayers(value, ability, look.element, path + "." + ability, problems));
    return look;
}

float StrikeArea::unit() const {
    if (form == Beam) return width;
    return std::min(form == Ring ? radius - inner : radius, LARGEST_UNIT);
}

bool StrikeArea::sameAs(const StrikeArea& other) const {
    return attack == other.attack && echo == other.echo && form == other.form && std::abs(whole - other.whole) < 1e-3f && std::abs(inner - other.inner) < 1e-3f &&
           length(centre - other.centre) < SAME_PLACE;
}

int itemsOf(const EffectLayer& layer, const StrikeArea& area) {
    if (layer.place == LayerPlace::Middle || layer.place == LayerPlace::Rim) return 1;
    const float along = area.form == StrikeArea::Beam ? area.radius - area.inner : TURN * area.middle();
    const bool measured = layer.gap > 0 && area.form != StrikeArea::Disc;
    return std::clamp(measured ? int(along / (layer.gap * area.unit())) : layer.count, 1, MOST_LAYER_ITEMS);
}

float unitOf(const EffectLayer& layer, const StrikeArea& area) { return layer.place == LayerPlace::Rim ? area.middle() : area.unit(); }

StrikeSpot spotOf(const EffectLayer& layer, const StrikeArea& area, int item, int items) {
    const float share = (float(item) + 0.5f) / float(std::max(1, items));
    if (area.form == StrikeArea::Beam && layer.place != LayerPlace::Middle) {
        const Vec2 way = heading(area.yaw), aside{way.y, -way.x};
        const float along = area.inner + (area.radius - area.inner) * share;
        const float opened = area.fans ? along / area.radius : 1.0f;
        const Vec2 at = area.centre + way * along + aside * (laneSway(along, area.inner, area.bend) + (scatter(item, 3.1f) - 0.5f) * area.width * layer.reach * opened);
        return {{at.x, 0, at.y}, way};
    }
    const Vec2 out = heading(layer.place == LayerPlace::Area ? float(item) * GOLDEN : (share + 0.03f * scatter(item, 1.7f)) * TURN);
    float distance = 0;
    if (layer.place == LayerPlace::Circle) distance = area.form == StrikeArea::Ring ? area.middle() + (scatter(item, 5.3f) - 0.5f) * (area.radius - area.inner) * layer.reach : area.radius * layer.reach;
    if (layer.place == LayerPlace::Area) distance = area.form == StrikeArea::Ring ? area.inner + (area.radius - area.inner) * scatter(item, 5.3f) : area.radius * layer.reach * std::sqrt(share);
    const Vec2 at = area.centre + out * distance;
    return {{at.x, 0, at.y}, out};
}

void appendLayer(const EffectLayer& layer, const TitanLook& look, const StrikeSpot* spots, int items, float unit, const LayerMoment& now, std::vector<EffectShape>& out) {
    for (int k = 0; k < items; ++k) {
        const float own = scatter(k, now.seed);
        const float begins = layer.time.from + layer.delay * float(k), lasts = layer.time.to - layer.time.from;
        float t = now.standing ? STEADY_AGE : (now.age - begins) / lasts;
        if (layer.period > 0) t = shareOf(now.age / layer.period + own);
        if (t < 0 || t >= 1) continue;
        const float grown = 1.0f - (1.0f - t) * (1.0f - t), varied = layer.place == LayerPlace::Middle || layer.place == LayerPlace::Rim ? 1.0f : 0.75f + 0.5f * own;
        EffectShape s;
        s.kind = layer.kind;
        const float carried = layer.drift * unit * grown;
        s.pos = spots[k].at + Vec3{spots[k].out.x * carried, layer.lift + layer.climb * grown, spots[k].out.y * carried};
        s.size = layer.size.at(grown) * unit * varied;
        s.height = layer.height.at(grown) * varied;
        s.age = t;
        s.seed = own;
        s.alpha = layer.alpha * now.strength;
        s.color = look.tone(layer.tone);
        s.accent = look.ember;
        s.yaw = layer.lean != 0 || layer.place == LayerPlace::Beam ? std::atan2(spots[k].out.x, spots[k].out.y) : own * TURN;
        s.up = normalize(Vec3{spots[k].out.x * layer.lean, 1, spots[k].out.y * layer.lean});
        s.span = layer.turns;
        if (layer.kind == EffectKind::Element || layer.kind == EffectKind::Stream) s.span = float(layer.element);
        if (layer.kind == EffectKind::Orbit) s.span = float(layer.element) + CLOSED_RIBBON;
        if (layer.kind == EffectKind::Magma) s.span = 0;
        if (layer.kind == EffectKind::Smoke) s.span = -layer.heat;
        if (layer.kind == EffectKind::Smoke || (!upright(layer.kind) && layer.kind == EffectKind::Element)) s.pos.y += 0.3f * s.size;
        out.push_back(s);
    }
}

float lastingSeconds(const std::vector<EffectLayer>& layers) {
    float last = 0;
    for (const EffectLayer& layer : layers) last = std::max(last, layer.time.to + layer.delay * float(MOST_LAYER_ITEMS));
    return last;
}

float grownShare(float age, float seconds) {
    const float rising = std::clamp(age / GROWTH_RISES, 0.0f, 1.0f), sinking = std::clamp((seconds - age) / GROWTH_SINKS, 0.0f, 1.0f);
    return std::min(1.0f - (1.0f - rising) * (1.0f - rising) * (1.0f - rising), sinking * sinking * (3.0f - 2.0f * sinking));
}

float lingersFor(const StrikeCarrier& carrier) { return carrier.way == CarrierWay::Passes ? carrier.lead : carrier.way == CarrierWay::Doubles ? DOUBLE_LINGERS : 0.0f; }

float shownShare(const StrikeCarrier& carrier, float left) {
    const float after = lingersFor(carrier);
    if (after <= 0) return left > 0 ? 1.0f : 0.0f;
    const float arrival = std::clamp((carrier.lead - left) / CARRIER_FADE, 0.0f, 1.0f), farewell = std::clamp((after + left) / CARRIER_FADE, 0.0f, 1.0f);
    return std::min(arrival, farewell);
}

Vec2 passingWay(Vec3 to) {
    const float turn = to.x * 0.137f + to.z * 0.071f;
    return {std::sin(turn), std::cos(turn)};
}

Vec3 carrierAt(const StrikeCarrier& carrier, Vec3 from, Vec3 to, float left) {
    if (carrier.way == CarrierWay::Doubles) return to;
    if (carrier.way == CarrierWay::Passes) {
        const Vec2 ahead = passingWay(to) * (-left * carrier.speed);
        return to + Vec3{ahead.x, carrier.height, ahead.y};
    }
    const float way = std::clamp(1.0f - left / carrier.lead, 0.0f, 1.0f);
    if (carrier.way == CarrierWay::Falls) return to + Vec3{0.25f, 1, 0.12f} * (carrier.height * (1.0f - way * (0.55f + 0.45f * way)));
    return from + (to - from) * way + Vec3{0, 4.0f * carrier.height * way * (1.0f - way), 0};
}

std::vector<StrikeArea> StrikeWatch::landed(const std::vector<StrikeArea>& now) {
    std::vector<StrikeArea> gone;
    for (const StrikeArea& old : before_)
        if (!old.lasting() && old.left < LATEST && std::none_of(now.begin(), now.end(), [&](const StrikeArea& area) { return area.sameAs(old); })) gone.push_back(old);
    before_ = now;
    return gone;
}

}
