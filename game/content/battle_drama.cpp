#include "game/content/battle_drama.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {

constexpr std::array<const char*, size_t(DramaLevel::Count)> LEVEL_NAMES{"voll", "ruhig", "aus"};
constexpr std::array<float, 5> CUT_ANGLES{0.52f, -0.68f, 0.18f, -0.33f, 0.95f};
constexpr float DRAWINGS_PER_SECOND = 24.0f;
constexpr float HEAVY_DAMAGE = 25.0f;

float pulseOf(DramaCue cue) {
    switch (cue) {
        case DramaCue::Heavy: return 0.3f;
        case DramaCue::Critical: return 0.8f;
        case DramaCue::Finisher:
        case DramaCue::Parry:
        case DramaCue::Evade: return 1.0f;
    }
    return 0;
}

bool opensImpact(DramaCue cue) { return cue == DramaCue::Critical || cue == DramaCue::Finisher || cue == DramaCue::Parry; }

struct SwingPlane {
    Vec3 up, forward, side;
    float yaw;
    float angleOf(Vec3 v) const { return std::atan2(dot(v, side), dot(v, forward)); }
};

SwingPlane planeOf(Vec3 up, Vec3 towards) {
    float yaw = std::atan2(towards.x, towards.z);
    Vec3 heading{std::sin(yaw), 0, std::cos(yaw)};
    constexpr float ALONG_AXIS = 0.95f;
    if (std::abs(dot(heading, up)) > ALONG_AXIS) {
        yaw += PI * 0.5f;
        heading = {std::sin(yaw), 0, std::cos(yaw)};
    }
    const Vec3 forward = normalize(heading - up * dot(heading, up));
    return {up, forward, cross(up, forward), yaw};
}

float unwrapped(float angle, float near) {
    while (angle - near > PI) angle -= 2 * PI;
    while (angle - near < -PI) angle += 2 * PI;
    return angle;
}

EffectShape strokeOver(const EffectShape& slash) {
    constexpr float LARGER = 1.18f, WIDER = 1.12f, SEE_THROUGH = 0.6f;
    const Vec3 up = normalize(slash.up);
    const Vec3 heading{std::sin(slash.yaw), 0, std::cos(slash.yaw)};
    const Vec3 forward = normalize(heading - up * dot(heading, up));
    const Vec3 across = cross(up, forward) * std::cos(slash.height) + up * std::sin(slash.height);
    EffectShape stroke = slash;
    stroke.kind = EffectKind::Brush;
    stroke.alpha *= SEE_THROUGH;
    stroke.up = cross(forward, across);
    stroke.size *= LARGER;
    stroke.span *= WIDER;
    stroke.height = planeOf(stroke.up, heading).angleOf(forward);
    return stroke;
}

}  // namespace

const char* dramaName(DramaLevel level) { return LEVEL_NAMES[size_t(level)]; }

bool parseDrama(const std::string& name, DramaLevel& out) {
    const auto found = std::find(LEVEL_NAMES.begin(), LEVEL_NAMES.end(), name);
    if (found == LEVEL_NAMES.end()) return false;
    out = DramaLevel(found - LEVEL_NAMES.begin());
    return true;
}

DramaLevel nextDrama(DramaLevel level) { return DramaLevel((int(level) + 1) % int(DramaLevel::Count)); }

std::optional<DramaCue> dramaCueOf(const CombatEvent& event, const Actor& hero) {
    if (event.type == CombatEvent::PerfectDodge && event.target == hero.id) return hero.ability.active() ? DramaCue::Parry : DramaCue::Evade;
    if (event.attacker != hero.id || event.target == hero.id) return {};
    if (event.type == CombatEvent::EchoBlast && event.skill >= 0) {
        const SkillDef& sk = abilityDef(classDef(hero.cls).skills[size_t(event.skill)].id, event.build);
        const int zone = event.step < sk.triggerCount ? sk.triggers[event.step].zone : -1;
        const ZoneKind kind = zone >= 0 ? sk.zones[size_t(zone)].kind : ZoneKind::None;
        return kind == ZoneKind::Rift || kind == ZoneKind::Stillness ? std::optional(DramaCue::Finisher) : std::nullopt;
    }
    if (event.type == CombatEvent::Flourish && BodyFlourish(event.step) == BodyFlourish::Finisher) return DramaCue::Finisher;
    if (event.type != CombatEvent::Hit && event.type != CombatEvent::Kill) return {};
    if (event.critical) return DramaCue::Critical;
    return event.damage >= HEAVY_DAMAGE ? std::optional(DramaCue::Heavy) : std::nullopt;
}

Vec3 heroInk(ClassId cls) {
    switch (cls) {
        case ClassId::Klinge: return {0.74f, 0.26f, 1.0f};
        case ClassId::Feldscher: return {0.28f, 0.94f, 0.56f};
        case ClassId::Ronin: return {0.48f, 0.76f, 1.0f};
        case ClassId::Schuetze: return {0.4f, 0.7f, 1.0f};
        case ClassId::Bollwerk:
        case ClassId::Count: break;
    }
    return {1.0f, 0.56f, 0.18f};
}

void BattleDrama::choose(DramaLevel level) {
    *this = {};
    level_ = level;
}

bool BattleDrama::strike(DramaCue cue, Vec3 where, Vec3 accent) {
    if (level_ == DramaLevel::Off) return false;
    pulse_ = std::max(pulse_, pulseOf(cue));
    picture_.accent = accent;
    if (cue == DramaCue::Evade || cue == DramaCue::Parry) evade_ = EVADE_SECONDS;
    if (level_ != DramaLevel::Full || !opensImpact(cue) || impactPause_ > 0) return false;
    impactRuns_ = true;
    impactAge_ = -1;
    impactPause_ = IMPACT_PAUSE;
    impactAt_ = where;
    picture_.slashAngle = CUT_ANGLES[size_t(cuts_++) % CUT_ANGLES.size()];
    return true;
}

void BattleDrama::advance(float dt, float rush, Vec3 heroChest) {
    constexpr float PULSE_FADE = 7.0f, RUSH_FOLLOW = 14.0f, RUSH_STREAKS = 0.75f, CALM_SHARE = 0.4f;
    clock_ += dt;
    evade_ = std::max(0.0f, evade_ - dt);
    impactPause_ = std::max(0.0f, impactPause_ - dt);
    pulse_ *= std::exp(-dt * PULSE_FADE);
    rush_ += (std::clamp(rush, 0.0f, 1.0f) - rush_) * (1.0f - std::exp(-dt * RUSH_FOLLOW));
    if (impactRuns_) impactAge_ = impactAge_ < 0 ? 0 : impactAge_ + dt;
    if (impactAge_ >= PAPER_SECONDS + INK_SECONDS) impactRuns_ = false, impactAge_ = -1;

    const float drive = level_ == DramaLevel::Off ? 0.0f : std::max(pulse_, rush_ * RUSH_STREAKS);
    picture_.impact = !impactRuns_ ? ImpactFrame::None : impactAge_ < PAPER_SECONDS ? ImpactFrame::Paper : ImpactFrame::Ink;
    picture_.streaks = level_ == DramaLevel::Full ? drive : drive * CALM_SHARE;
    picture_.blur = level_ == DramaLevel::Full ? drive * drive : 0.0f;
    picture_.focus = impactRuns_ ? impactAt_ : heroChest;
    picture_.drawing = std::floor(std::fmod(clock_, 60.0f) * DRAWINGS_PER_SECOND);
}

std::optional<EffectShape> brushStroke(const SwingPath& path, Vec3 ink) {
    constexpr float LEAST_TURN = 0.35f, LARGER = 1.12f, WIDER = 1.3f, WIDEST = 5.0f, LEAST_REACH = 0.3f;
    std::array<Vec3, 3> arm;
    float reach = 0;
    for (size_t i = 0; i < arm.size(); ++i) {
        arm[i] = path.tip[i] - path.pivot;
        reach = std::max(reach, length(arm[i]));
    }
    const Vec3 axis = cross(arm[0], arm[1]) + cross(arm[1], arm[2]);
    if (reach < LEAST_REACH || length(axis) < 1e-3f) return {};
    const SwingPlane plane = planeOf(normalize(axis), arm[1]);
    const float middle = plane.angleOf(arm[1]);
    const float from = unwrapped(plane.angleOf(arm[0]), middle), to = unwrapped(plane.angleOf(arm[2]), middle);
    if (to - from < LEAST_TURN) return {};
    EffectShape stroke;
    stroke.kind = EffectKind::Brush;
    stroke.pos = path.pivot;
    stroke.size = reach * LARGER;
    stroke.up = plane.up;
    stroke.yaw = plane.yaw;
    stroke.height = (from + to) * 0.5f;
    stroke.span = std::min((to - from) * WIDER, WIDEST);
    stroke.color = ink;
    stroke.accent = ink * 0.35f + Vec3{0.65f, 0.65f, 0.65f};
    stroke.seed = std::fmod(std::abs(path.tip[1].x * 3.7f + path.tip[1].z * 5.3f), 10.0f);
    return stroke;
}

void exaggerate(std::vector<EffectShape>& shapes, size_t first) {
    constexpr float LARGER = 1.45f;
    const size_t drawn = shapes.size();
    int strokes = 0;
    for (size_t i = first; i < drawn; ++i) {
        switch (shapes[i].kind) {
            case EffectKind::Star: shapes[i].size *= LARGER; break;
            case EffectKind::Streak:
                shapes[i].size *= LARGER;
                shapes[i].height *= LARGER;
                break;
            case EffectKind::Slash: {
                if (shapes[i].size > MAX_STROKE_REACH || strokes++ >= MAX_STROKES_OVER_ONE_EFFECT) break;
                const EffectShape stroke = strokeOver(shapes[i]);
                shapes.push_back(stroke);
                break;
            }
            default: break;
        }
    }
}

float smearAt(float time, float strike) {
    constexpr float BEFORE = 0.065f, AFTER = 0.02f;
    if (strike < 0 || time <= strike - BEFORE || time >= strike + AFTER) return 0;
    return std::sin((time - (strike - BEFORE)) / (BEFORE + AFTER) * PI);
}

Mat4 stretchAlong(Vec3 pivot, Vec3 direction, float factor) {
    const Vec3 d = normalize(direction);
    const std::array<float, 3> along{d.x, d.y, d.z};
    Mat4 stretch;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col) stretch(row, col) += (factor - 1) * along[size_t(row)] * along[size_t(col)];
    return Mat4::translate(pivot) * stretch * Mat4::translate(pivot * -1.0f);
}

}  // namespace game
