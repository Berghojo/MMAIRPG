#include "game/content/death_show.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>

#include "game/sim/character.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float DEEPEST = -200.0f, HIGHEST = 40.0f;

bool readFile(const std::string& path, JsonVal& root, std::vector<std::string>& problems) {
    std::ifstream file(path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), {});
    if (!text.empty() && parseJson(text, root)) return true;
    problems.push_back(path + ": nicht lesbar");
    return false;
}

std::vector<EntranceMoment> readMoments(const JsonVal& root, const std::string& where, Element element, const PieceTest& known, std::vector<std::string>& problems) {
    std::vector<EntranceMoment> moments;
    const JsonVal* list = root.get("ereignisse");
    if (!list || list->arr.empty()) problems.push_back(where + ": 'ereignisse' fehlt");
    for (size_t i = 0; list && i < list->arr.size(); ++i) {
        const std::string here = where + ".ereignisse[" + std::to_string(i) + "]";
        moments.push_back(readShowMoment(JsonReader(list->arr[i], here, problems), element, known, here, problems));
        if (i > 0 && moments[i].at < moments[i - 1].at) problems.push_back(here + ": 'zeit' muss steigen");
    }
    return moments;
}

std::vector<CurvePoint> readSinking(const JsonReader& r) {
    std::vector<CurvePoint> curve;
    const JsonVal* list = r.json().get("sinkt");
    for (size_t i = 0; list && i < list->arr.size(); ++i) {
        const std::vector<JsonVal>& key = list->arr[i].arr;
        const bool valid = key.size() >= 2 && (curve.empty() || key[0].asFloat() > curve.back().at) && key[1].asFloat() >= DEEPEST && key[1].asFloat() <= HIGHEST;
        if (!valid) r.complain("'sinkt' braucht steigende Zeiten [Sekunde, Hoehe]");
        if (!valid) return {};
        curve.push_back({key[0].asFloat(), key[1].asFloat(), key.size() > 2});
    }
    if (curve.size() < 2 || curve.front().at != 0 || curve.front().value != 0) r.complain("'sinkt' muss mit [0, 0] beginnen");
    return curve;
}
}

float TitanDeath::heightAt(float seconds) const {
    if (sinks.empty() || seconds <= 0) return 0;
    if (seconds >= sinks.back().at) return sinks.back().value;
    const size_t to = size_t(std::upper_bound(sinks.begin(), sinks.end(), seconds, [](float t, const CurvePoint& p) { return t < p.at; }) - sinks.begin());
    return curveBetween(sinks[to > 1 ? to - 2 : 0], sinks[to - 1], sinks[to], sinks[std::min(to + 1, sinks.size() - 1)], seconds);
}

float TitanDeath::fadedAt(float seconds) const { return std::clamp((seconds - fades.from) / std::max(0.01f, fades.to - fades.from), 0.0f, 1.0f); }

DeathShow loadFoeDeath(const std::string& directory, const std::string& enemy, Element element, std::vector<std::string>& problems) {
    JsonVal root;
    const std::string path = directory + "/" + enemy + ".json";
    if (!readFile(path, root, problems)) return {};
    const auto known = [](const std::string& bone) { return bone == "core" || humanoidRig().skel.find(bone) >= 0; };
    return {readMoments(root, path, element, known, problems)};
}

TitanDeath readTitanDeath(const JsonVal& root, const std::string& where, const ColossalDef& titan, Element element, std::vector<std::string>& problems) {
    TitanDeath death;
    const JsonReader top(root, where, problems);
    death.sinks = readSinking(top);
    top.number("aufprall", death.crash, 0, COLOSSAL_DEATH_SECONDS);
    if (const JsonVal* fades = root.get("schwindet"); fades && fades->arr.size() == 2) death.fades = {fades->arr[0].asFloat(), fades->arr[1].asFloat()};
    const auto known = [&](const std::string& piece) { return indexOfId(titan.figure, piece) >= 0; };
    death.moments = readMoments(root, where, element, known, problems);
    return death;
}

TitanDeath loadTitanDeath(const std::string& directory, const ColossalDef& titan, Element element, std::vector<std::string>& problems) {
    JsonVal root;
    const std::string path = directory + "/" + titan.id + ".json";
    return readFile(path, root, problems) ? readTitanDeath(root, path, titan, element, problems) : TitanDeath{};
}

}
