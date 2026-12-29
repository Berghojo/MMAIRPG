#pragma once
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "engine/audio/sounds.hpp"
#include "engine/core/vecmath.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/json_reader.hpp"
#include "game/content/motion_curve.hpp"
#include "game/content/titan_effects.hpp"

namespace game {

struct EntranceShot {
    Span time, angle, distance, height, look, field;
    std::string piece;
};

struct EntranceMoment {
    float at = 0, reach = 20, lift = 0, force = 0;
    std::string piece;
    std::vector<EffectLayer> layers;
    StrikeSparks sparks;
    std::optional<mm::Sfx> sound;
};

struct TitanEntrance {
    std::vector<CurvePoint> climb;
    std::vector<EntranceShot> shots;
    std::vector<EntranceMoment> moments;
    Span title{9, 12};

    bool loaded() const { return !climb.empty() && !shots.empty(); }
    float heightAt(float seconds) const;
    const EntranceShot& shotAt(float seconds) const;
    float titleShown(float seconds) const;
};

struct EntranceView {
    mm::Vec3 eye, target;
    float field = 45;
};

struct EntranceFraming {
    float turn = 0, lift = 0, closeness = 1;
};

EntranceView viewOf(const EntranceShot& shot, float seconds, mm::Vec3 ground, float yaw, const mm::Vec3* piece, const EntranceFraming& framing = {});

using SightTest = std::function<bool(mm::Vec3 eye, mm::Vec3 point)>;
EntranceFraming clearFraming(const EntranceShot& shot, mm::Vec3 ground, float yaw, const mm::Vec3* piece, float girth, const SightTest& blocked);

using PieceTest = std::function<bool(const std::string& piece)>;
EntranceMoment readShowMoment(const JsonReader& r, mm::Element element, const PieceTest& known, const std::string& where, std::vector<std::string>& problems);
TitanEntrance readTitanEntrance(const mm::JsonVal& root, const std::string& where, const ColossalDef& titan, mm::Element element, std::vector<std::string>& problems);
TitanEntrance loadTitanEntrance(const std::string& directory, const ColossalDef& titan, mm::Element element, std::vector<std::string>& problems);

}
