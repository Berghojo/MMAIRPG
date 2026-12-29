#include "game/content/titan_entrance.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

#include "game/content/json_reader.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float DEGREES = 3.14159265f / 180.0f, HIGHEST = 400.0f, TITLE_FADE = 0.5f;

float smooth(float x) { return x * x * (3.0f - 2.0f * x); }

std::optional<Sfx> soundNamed(const std::string& name) {
    for (int k = 0; k < int(Sfx::Count); ++k)
        if (name == sfxName(Sfx(k))) return Sfx(k);
    return std::nullopt;
}

bool pieceOf(const ColossalDef& titan, const std::string& name) {
    return name.empty() || std::any_of(titan.figure.begin(), titan.figure.end(), [&](const FigurePiece& piece) { return piece.id == name; });
}

void readPair(const JsonReader& r, const char* key, Span& out) {
    const JsonVal* v = r.json().get(key);
    if (!v || v->arr.size() != 2 || v->arr[0].kind != JsonVal::Num || v->arr[1].kind != JsonVal::Num) return r.complain(std::string("'") + key + "' muss [von, bis] sein");
    out = {v->arr[0].asFloat(), v->arr[1].asFloat()};
}

std::vector<CurvePoint> readClimb(const JsonReader& r) {
    std::vector<CurvePoint> climb;
    const JsonVal* list = r.json().get("steigt");
    for (size_t i = 0; list && i < list->arr.size(); ++i) {
        const JsonVal& key = list->arr[i];
        const bool valid = key.arr.size() >= 2 && key.arr[0].kind == JsonVal::Num && key.arr[1].kind == JsonVal::Num;
        if (!valid || (!climb.empty() && key.arr[0].asFloat() <= climb.back().at) || std::abs(key.arr[1].asFloat()) > HIGHEST) {
            r.complain("'steigt' braucht steigende Zeiten [Sekunde, Hoehe]");
            return {};
        }
        climb.push_back({key.arr[0].asFloat(), key.arr[1].asFloat(), key.arr.size() > 2});
    }
    if (climb.size() < 2 || climb.back().value != 0) r.complain("'steigt' muss bei Hoehe 0 enden");
    return climb;
}

EntranceShot readShot(const JsonReader& r, const ColossalDef& titan) {
    EntranceShot shot;
    readPair(r, "zeit", shot.time);
    readPair(r, "winkel", shot.angle);
    readPair(r, "abstand", shot.distance);
    readPair(r, "hoehe", shot.height);
    readPair(r, "blick", shot.look);
    readPair(r, "bild", shot.field);
    shot.piece = r.text("auf");
    if (!pieceOf(titan, shot.piece)) r.complain("unbekanntes Teil '" + shot.piece + "'");
    if (shot.time.to <= shot.time.from || std::min(shot.distance.from, shot.distance.to) < 5 || std::min(shot.field.from, shot.field.to) < 15) r.complain("unbrauchbare Einstellung");
    return shot;
}

}

EntranceMoment readShowMoment(const JsonReader& r, Element element, const PieceTest& known, const std::string& where, std::vector<std::string>& problems) {
    EntranceMoment m;
    r.number("zeit", m.at, 0, 60, true);
    r.number("weite", m.reach, 1, 80);
    r.number("hub", m.lift, -100, 300);
    r.number("wucht", m.force, 0, 1);
    m.piece = r.text("teil");
    if (!m.piece.empty() && !known(m.piece)) r.complain("unbekanntes Teil '" + m.piece + "'");
    readEffectLayers(r.json().get("schichten"), element, where, m.layers, problems);
    if (const JsonVal* sparks = r.json().get("funken")) m.sparks = readStrikeSparks(JsonReader(*sparks, where + ".funken", problems));
    const std::string sound = r.text("klang");
    if (!sound.empty() && !(m.sound = soundNamed(sound))) r.complain("unbekannter Klang '" + sound + "'");
    return m;
}

float TitanEntrance::heightAt(float seconds) const {
    if (climb.empty()) return 0;
    if (seconds <= climb.front().at) return climb.front().value;
    if (seconds >= climb.back().at) return climb.back().value;
    const size_t to = size_t(std::upper_bound(climb.begin(), climb.end(), seconds, [](float t, const CurvePoint& p) { return t < p.at; }) - climb.begin());
    const size_t from = to - 1;
    return curveBetween(climb[from > 0 ? from - 1 : 0], climb[from], climb[to], climb[std::min(to + 1, climb.size() - 1)], seconds);
}

const EntranceShot& TitanEntrance::shotAt(float seconds) const {
    for (const EntranceShot& shot : shots)
        if (seconds < shot.time.to) return shot;
    return shots.back();
}

float TitanEntrance::titleShown(float seconds) const { return std::clamp(std::min(seconds - title.from, title.to - seconds) / TITLE_FADE, 0.0f, 1.0f); }

EntranceView viewOf(const EntranceShot& shot, float seconds, Vec3 ground, float yaw, const Vec3* piece, const EntranceFraming& framing) {
    const float share = smooth(std::clamp((seconds - shot.time.from) / (shot.time.to - shot.time.from), 0.0f, 1.0f));
    const float angle = yaw + (shot.angle.at(share) + framing.turn) * DEGREES;
    EntranceView view;
    view.eye = ground + Vec3{std::sin(angle), 0, std::cos(angle)} * (shot.distance.at(share) * framing.closeness) + Vec3{0, shot.height.at(share) + framing.lift, 0};
    view.target = (piece ? *piece : ground) + Vec3{0, shot.look.at(share), 0};
    view.field = shot.field.at(share);
    return view;
}

EntranceFraming clearFraming(const EntranceShot& shot, Vec3 ground, float yaw, const Vec3* piece, float girth, const SightTest& blocked) {
    constexpr float TURNS[] = {0, 25, -25, 50, -50, 80, -80, 120, -120, 160}, LIFTS[] = {0, 8, 18, 32, 50}, CLOSENESS[] = {1, 0.8f, 0.62f};
    constexpr float HIDDEN_COST = 1.0f, TURN_COST = 0.03f, LIFT_COST = 0.05f, CLOSE_COST = 3.0f;
    constexpr int MOMENTS = 5;
    const auto hiddenShare = [&](const EntranceFraming& framing, float enough) {
        float hidden = 0;
        for (int k = 0; k < MOMENTS && hidden < enough; ++k) {
            const float share = float(k) / float(MOMENTS - 1);
            const EntranceView view = viewOf(shot, shot.time.from + (shot.time.to - shot.time.from) * share, ground, yaw, piece, framing);
            const Vec3 way = view.target - view.eye;
            const Vec3 side = normalize(Vec3{-way.z, 0, way.x}) * girth;
            for (const Vec3& point : {view.target, view.target + side, view.target - side}) hidden += blocked(view.eye, point) ? HIDDEN_COST : 0.0f;
        }
        return hidden;
    };
    EntranceFraming best;
    float least = 1e9f;
    for (const float closeness : CLOSENESS)
        for (const float lift : LIFTS)
            for (const float turn : TURNS) {
                const EntranceFraming framing{turn, lift, closeness};
                const float effort = std::abs(turn) * TURN_COST + lift * LIFT_COST + (1.0f - closeness) * CLOSE_COST;
                if (effort >= least) continue;
                if (const float cost = effort + hiddenShare(framing, least - effort); cost < least) least = cost, best = framing;
            }
    return best;
}

TitanEntrance readTitanEntrance(const JsonVal& root, const std::string& where, const ColossalDef& titan, Element element, std::vector<std::string>& problems) {
    TitanEntrance entrance;
    const JsonReader top(root, where, problems);
    entrance.climb = readClimb(top);
    readPair(top, "titel", entrance.title);
    const auto each = [&](const char* key, auto&& read) {
        const JsonVal* list = root.get(key);
        if (!list || list->arr.empty()) return top.complain(std::string("'") + key + "' fehlt");
        for (size_t i = 0; i < list->arr.size(); ++i) read(list->arr[i], where + "." + key + "[" + std::to_string(i) + "]");
    };
    each("kamera", [&](const JsonVal& value, const std::string& here) { entrance.shots.push_back(readShot(JsonReader(value, here, problems), titan)); });
    each("ereignisse", [&](const JsonVal& value, const std::string& here) { entrance.moments.push_back(readShowMoment(JsonReader(value, here, problems), element, [&](const std::string& piece) { return pieceOf(titan, piece); }, here, problems)); });
    for (size_t i = 1; i < entrance.shots.size(); ++i)
        if (std::abs(entrance.shots[i].time.from - entrance.shots[i - 1].time.to) > 1e-3f) top.complain("'kamera' hat eine Luecke");
    return entrance;
}

TitanEntrance loadTitanEntrance(const std::string& directory, const ColossalDef& titan, Element element, std::vector<std::string>& problems) {
    const std::string path = directory + "/" + titan.id + ".json";
    std::ifstream file(path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), {});
    JsonVal root;
    if (text.empty() || !parseJson(text, root)) {
        problems.push_back(path + ": nicht lesbar");
        return {};
    }
    return readTitanEntrance(root, path, titan, element, problems);
}

}
