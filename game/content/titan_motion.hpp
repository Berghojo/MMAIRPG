#pragma once
#include <string>
#include <vector>

#include "engine/core/json.hpp"
#include "engine/core/vecmath.hpp"
#include "game/content/district_defs.hpp"

namespace game {

struct PieceShift {
    mm::Vec3 turn, move;
};

struct MotionKey {
    float at = 0;
    PieceShift shift;
    bool blow = false;
};

struct MotionTrack {
    int piece = 0;
    std::vector<MotionKey> keys;
};

struct TitanClip {
    std::string name;
    float windup = 0, ends = 3, weight = 0;
    std::vector<float> blows;
    std::vector<MotionTrack> tracks;
};

struct TitanClips {
    std::vector<TitanClip> clips;
    const TitanClip* find(const std::string& name) const;
};

constexpr const char* TITAN_BODY = "koerper";
constexpr const char* TITAN_STAGGER = "taumeln";
constexpr const char* TITAN_RITUAL = "ritual";
constexpr const char* TITAN_ENTRANCE = "auftritt";

TitanClips readTitanClips(const mm::JsonVal& root, const std::string& where, const ColossalDef& titan, std::vector<std::string>& problems);
TitanClips loadTitanClips(const std::string& directory, const ColossalDef& titan, std::vector<std::string>& problems);

PieceShift shiftAt(const MotionTrack& track, float at);
mm::Mat4 shifted(const PieceShift& shift);

class TitanMotion {
public:
    static constexpr float BLEND_SECONDS = 0.9f;

    TitanMotion() : TitanMotion(0) {}
    explicit TitanMotion(size_t pieces) : shown_(pieces + 1), left_(pieces + 1) {}
    void show(const TitanClip* clip, int take, float at, float dt);
    const PieceShift& body() const { return shown_.back(); }
    const std::vector<PieceShift>& shown() const { return shown_; }

private:
    std::vector<PieceShift> shown_, left_;
    const TitanClip* clip_ = nullptr;
    int take_ = 0;
    float blended_ = BLEND_SECONDS;
};

}
