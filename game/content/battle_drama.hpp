#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/render/effect_shape.hpp"
#include "engine/render/screen_drama.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

/** How far the picture exaggerates the player's own hero. Everybody else is always drawn plainly. */
enum class DramaLevel : uint8_t { Full, Calm, Off, Count };
const char* dramaName(DramaLevel level);
bool parseDrama(const std::string& name, DramaLevel& out);
DramaLevel nextDrama(DramaLevel level);

enum class DramaCue : uint8_t { Heavy, Critical, Finisher, Parry, Evade };
/** What an event means for the hero `hero`, nothing when somebody else caused it. */
std::optional<DramaCue> dramaCueOf(const CombatEvent& event, const Actor& hero);

mm::Vec3 heroInk(ClassId cls);

/** Turns the hero's deeds into impact frames, speed lines and afterimages. Client picture only, the sim never reads it. */
class BattleDrama {
public:
    static constexpr float IMPACT_PAUSE = 0.8f;  // least seconds between two impact frames, keeps flashes below three a second
    static constexpr float PAPER_SECONDS = 0.034f, INK_SECONDS = 0.034f;
    static constexpr float EVADE_SECONDS = 0.45f;

    void choose(DramaLevel level);
    DramaLevel level() const { return level_; }
    /** True when the cue opens an impact frame. */
    bool strike(DramaCue cue, mm::Vec3 where, mm::Vec3 accent);
    /** `rush` 0..1: how fast the hero shoots through the world right now. */
    void advance(float dt, float rush, mm::Vec3 heroChest);
    const mm::ScreenDrama& picture() const { return picture_; }
    bool drawsBrush() const { return level_ != DramaLevel::Off; }
    bool drawsAfterimages() const { return level_ != DramaLevel::Off; }
    bool stretchesPoses() const { return level_ == DramaLevel::Full; }
    bool widensView() const { return level_ == DramaLevel::Full; }
    bool evading() const { return evade_ > 0; }

private:
    DramaLevel level_ = DramaLevel::Full;
    float impactAge_ = -1, impactPause_ = 0, pulse_ = 0, rush_ = 0, evade_ = 0, clock_ = 0;
    bool impactRuns_ = false;
    int cuts_ = 0;
    mm::Vec3 impactAt_;
    mm::ScreenDrama picture_;
};

/** Three moments of a weapon's tip around the blow and the point it turns about. */
struct SwingPath {
    mm::Vec3 pivot;
    std::array<mm::Vec3, 3> tip;
};
/** The brush stroke through a swing, a little larger than the real one; nothing when the weapon hardly turns. */
std::optional<mm::EffectShape> brushStroke(const SwingPath& path, mm::Vec3 ink);
constexpr float BRUSH_SECONDS = 0.42f;
constexpr float MAX_STROKE_REACH = 3.2f;
constexpr int MAX_STROKES_OVER_ONE_EFFECT = 2;
/** Enlarges the sparks and rays from `first` on and lays brush strokes over the nearest slashes, never over wide sweeps that would hide the enemies. */
void exaggerate(std::vector<mm::EffectShape>& shapes, size_t first);

/** 0..1: how strongly a limb smears at `time` of a swing that lands at `strike`; only the few frames before the blow. */
float smearAt(float time, float strike);
/** Stretches space along `direction` about `pivot`. */
mm::Mat4 stretchAlong(mm::Vec3 pivot, mm::Vec3 direction, float factor);

}  // namespace game
