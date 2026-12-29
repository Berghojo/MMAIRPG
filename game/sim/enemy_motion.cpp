#include "game/sim/enemy_motion.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "game/content/json_reader.hpp"
#include "game/content/motion_curve.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/sim/character.hpp"
#include "game/sim/skill_anim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float RADIANS = PI / 180.0f, WIDEST_DEGREES = 360.0f, WIDEST_METRES = 1.5f, SHORTEST_LOOP = 0.5f, LONGEST_LOOP = 20.0f;
constexpr float FADE_IN = 0.16f, FADE_OUT = 0.34f, LEGS_FREE_DROP = 0.30f, LANDING_SECONDS = 0.12f;
constexpr float STANDING_SPEED = 0.1f, WALKING_SPEED = 0.9f, LAYER_FADE = 0.2f, SAME_MOMENT = 1e-3f, BLOW_GATHERS = 0.35f, CALM_LATENESS = 2.0f, GOLDEN = 0.618034f;

enum class Unit : uint8_t { Unused, Degrees, Metres, Share };

struct PartForm {
    const char* name;
    std::array<Unit, MOTION_NUMBERS> units;
    const char* order;
};

constexpr Unit NONE = Unit::Unused, TURN = Unit::Degrees, WAY = Unit::Metres, SHARE = Unit::Share;
constexpr std::array<PartForm, MOTION_PARTS> FORMS{{
    {"rumpf", {TURN, TURN, TURN, NONE, NONE, NONE}, "neigen, drehen, kippen"},
    {"kopf", {TURN, TURN, TURN, NONE, NONE, NONE}, "neigen, drehen, kippen"},
    {"arm_rechts", {TURN, TURN, TURN, TURN, NONE, NONE}, "vor, aussen, ellbogen, drehen"},
    {"arm_links", {TURN, TURN, TURN, NONE, NONE, NONE}, "vor, aussen, ellbogen"},
    {"stand", {WAY, WAY, WAY, WAY, TURN, TURN}, "tief, vor, seite, hoch, kreisel, becken"},
    {"beine", {WAY, WAY, WAY, WAY, WAY, NONE}, "links vor, rechts vor, breit, links hoch, rechts hoch"},
    {"koerper", {TURN, TURN, TURN, WAY, WAY, WAY}, "neigen, drehen, kippen, x, y, z"},
    {"vorderbeine", {WAY, SHARE, SHARE, NONE, NONE, NONE}, "hoch, gespreizt, eingerollt"},
    {"knie", {TURN, TURN, TURN, TURN, TURN, NONE}, "schenkel links, schenkel rechts, knie links, knie rechts, gespreizt"},
    {"gestalt", {SHARE, SHARE, SHARE, SHARE, WAY, NONE}, "breiter, hoeher, glut, zerfallen, versunken"},
}};

int partNamed(const std::string& name) {
    const auto found = std::find_if(FORMS.begin(), FORMS.end(), [&](const PartForm& form) { return name == form.name; });
    return found == FORMS.end() ? -1 : int(found - FORMS.begin());
}

bool readKey(const JsonVal& value, const PartForm& form, EnemyMotionKey& key) {
    if (value.arr.size() < 2 || value.arr.size() > MOTION_NUMBERS + 1) return false;
    for (const JsonVal& number : value.arr)
        if (number.kind != JsonVal::Num) return false;
    key.at = value.arr[0].asFloat();
    for (size_t i = 0; i + 1 < value.arr.size(); ++i) {
        const float number = value.arr[i + 1].asFloat();
        const bool turns = form.units[i] == Unit::Degrees;
        if (form.units[i] == Unit::Unused || std::abs(number) > (turns ? WIDEST_DEGREES : WIDEST_METRES)) return false;
        key.shift[i] = turns ? number * RADIANS : number;
    }
    return true;
}

bool readTrack(const JsonVal& value, size_t part, float first, std::vector<EnemyMotionKey>& track) {
    for (const JsonVal& entry : value.arr) {
        EnemyMotionKey key;
        if (!readKey(entry, FORMS[part], key)) return false;
        if (key.at < first || key.at > 1 || (!track.empty() && key.at <= track.back().at)) return false;
        if (MotionPart(part) == MotionPart::RightArm) key.shift[1] = -key.shift[1];
        track.push_back(key);
    }
    return !track.empty();
}

EnemyClip readClip(const std::string& name, const JsonVal& value, float first, const std::string& where, std::vector<std::string>& problems) {
    const JsonReader r(value, where + "." + name, problems);
    EnemyClip clip;
    clip.name = name;
    clip.blow = first < 0;
    r.flag("schlag", clip.blow);
    r.number("sekunden", clip.seconds, SHORTEST_LOOP, LONGEST_LOOP);
    r.number("umfang", clip.bulk, 0.5f, 3.0f);
    if (const JsonVal* impacts = value.get("aufschlag"))
        for (const JsonVal& at : impacts->arr) clip.impacts.push_back(at.asFloat());
    for (const auto& [part, keys] : value.obj) {
        if (part == "schlag" || part == "sekunden" || part == "umfang" || part == "aufschlag") continue;
        const int index = partNamed(part);
        if (index < 0) r.complain("unbekanntes Teil '" + part + "'");
        else if (!readTrack(keys, size_t(index), first, clip.tracks[size_t(index)])) r.complain("'" + part + "' braucht steigende Zeiten bis 1 und die Werte [zeit, " + FORMS[size_t(index)].order + "]");
    }
    return clip;
}

constexpr size_t SPIN = 4;

bool restsAtEnds(MotionPart part) { return part != MotionPart::RightArm && part != MotionPart::LeftArm; }
bool keepsTurned(MotionPart part, size_t number) { return part == MotionPart::Stand && number == SPIN; }

template <typename PointAt>
PartShift sampled(const std::vector<EnemyMotionKey>& keys, int from, float at, PointAt pointAt) {
    PartShift shift{};
    for (size_t i = 0; i < MOTION_NUMBERS; ++i) shift[i] = curveBetween(pointAt(keys, from - 1, i), pointAt(keys, from, i), pointAt(keys, from + 1, i), pointAt(keys, from + 2, i), at);
    return shift;
}

int lastKeyBefore(const std::vector<EnemyMotionKey>& keys, float at) {
    return int(std::upper_bound(keys.begin(), keys.end(), at, [](float t, const EnemyMotionKey& key) { return t < key.at; }) - keys.begin()) - 1;
}

float stillness(const CharacterState& state) { return 1.0f - smoothRange(STANDING_SPEED, WALKING_SPEED, length(state.velocity)); }

float freeOfActions(const CharacterState& state) {
    if (state.action == Action::None) return 1.0f;
    if (state.action == Action::Death) return 1.0f - smoothRange(0.0f, LAYER_FADE, state.actionTime);
    const float ends = animActionLength(state);
    return 1.0f - bump(0.0f, LAYER_FADE, std::max(LAYER_FADE, ends - LAYER_FADE), ends, state.actionTime);
}

float wholeRounds(float rounds) { return rounds - std::floor(rounds); }

void add(RestingShift& sum, const PartShift& shift, size_t part, float weight) {
    for (size_t i = 0; i < MOTION_NUMBERS; ++i) sum.parts[part][i] += weight * shift[i];
}

float lateSeconds(MotionPart part) {
    switch (part) {
        case MotionPart::Head: return 0.08f;
        case MotionPart::RightArm: return 0.06f;
        case MotionPart::LeftArm: return 0.13f;
        case MotionPart::Front: return 0.07f;
        default: return 0.0f;
    }
}

float lateBy(const EnemyClip& clip, MotionPart part, float seconds) {
    const SkillAnimTiming& timing = skillAnimTiming(clip.anim);
    const float awayFromBlow = clip.blow ? smoothRange(0.0f, BLOW_GATHERS, std::abs(seconds - timing.release)) : 1.0f;
    return lateSeconds(part) * awayFromBlow * smoothRange(0.0f, BLOW_GATHERS, std::min(seconds, timing.length - seconds));
}

float legsFree(const SkillPose& pose, const EnemyClip& clip, const SkillAnimTiming& timing, float seconds) {
    if (!clip.moves(MotionPart::Legs)) return 0;
    const float kneeling = smoothRange(0.0f, LEGS_FREE_DROP, pose.drop);
    const float flying = timing.dash > 0 ? bump(timing.release - 0.03f, timing.release + 0.03f, timing.impact(), timing.impact() + LANDING_SECONDS, seconds) : 0.0f;
    return std::max(kneeling, flying);
}
}

bool EnemyClip::empty() const {
    return std::all_of(tracks.begin(), tracks.end(), [](const auto& track) { return track.empty(); });
}

const EnemyClip* EnemyMotions::find(const std::string& ability) const {
    const auto found = std::find_if(abilities.begin(), abilities.end(), [&](const EnemyClip& clip) { return clip.name == ability; });
    return found == abilities.end() ? nullptr : &*found;
}

EnemyMotions readEnemyMotions(const JsonVal& root, const std::string& where, std::vector<std::string>& problems) {
    EnemyMotions motions;
    for (const auto& [name, value] : root.obj) {
        if (name == "ruhe") motions.idle = readClip(name, value, 0, where, problems);
        else if (name == "gang") motions.walk = readClip(name, value, 0, where, problems);
        else if (name == "treffer") motions.hit = readClip(name, value, 0, where, problems);
        else if (name == "tod") motions.death = readClip(name, value, 0, where, problems);
        else if (name == "alarm") motions.alarm = readClip(name, value, -1, where, problems);
        else motions.abilities.push_back(readClip(name, value, -1, where, problems));
    }
    motions.alarm.anim = SkillAnim::EnemyAlert;
    return motions;
}

EnemyMotions loadEnemyMotions(const std::string& directory, const std::string& enemy, std::vector<std::string>& problems) {
    const std::filesystem::path path = std::filesystem::path(directory) / (enemy + ".json");
    std::ifstream file(path, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    JsonVal root;
    if (!file.is_open() || !parseJson(text, root)) {
        problems.push_back(path.string() + ": nicht lesbar");
        return {};
    }
    return readEnemyMotions(root, enemy, problems);
}

const EnemyClip* clipOf(const CharacterState& state) {
    const bool playing = state.action == Action::Skill && state.clip && state.clip->anim == state.skillAnim;
    return playing ? state.clip : nullptr;
}

PartShift shiftDuring(const EnemyClip& clip, MotionPart part, float seconds) {
    const std::vector<EnemyMotionKey>& keys = clip.track(part);
    if (keys.empty()) return {};
    const SkillAnimTiming& timing = skillAnimTiming(clip.anim);
    const float follow = timing.length - timing.release;
    const auto secondsAt = [&](float at) { return timing.release + at * (at < 0 ? timing.release : follow); };
    const int from = lastKeyBefore(keys, seconds < timing.release ? seconds / timing.release - 1.0f : (seconds - timing.release) / follow);
    return sampled(keys, from, seconds, [&](const std::vector<EnemyMotionKey>& all, int index, size_t number) {
        const bool before = index < 0, after = index >= int(all.size());
        const EnemyMotionKey& key = all[size_t(std::clamp(index, 0, int(all.size()) - 1))];
        const float held = restsAtEnds(part) && (before || (after && !keepsTurned(part, number))) ? 0.0f : key.shift[number];
        const float at = before ? std::min(-1.0f, key.at - 1e-3f) : after ? std::max(1.0f, key.at + 1e-3f) : key.at;
        return CurvePoint{secondsAt(at), held, clip.blow && !before && !after && key.at == 0.0f};
    });
}

PartShift shiftInLoop(const EnemyClip& clip, MotionPart part, float round) {
    const std::vector<EnemyMotionKey>& keys = clip.track(part);
    if (keys.empty()) return {};
    const float at = wholeRounds(round);
    return sampled(keys, lastKeyBefore(keys, at), at, [](const std::vector<EnemyMotionKey>& all, int index, size_t number) {
        const int count = int(all.size()), turn = index < 0 ? -1 : index / count;
        const int within = std::max(0, index - turn * count);
        return CurvePoint{all[size_t(within)].at + float(turn), all[size_t(within)].shift[number], false};
    });
}

PartShift shiftOnce(const EnemyClip& clip, MotionPart part, float share) {
    const std::vector<EnemyMotionKey>& keys = clip.track(part);
    if (keys.empty()) return {};
    const float at = std::clamp(share, 0.0f, 1.0f);
    return sampled(keys, lastKeyBefore(keys, at), at, [&](const std::vector<EnemyMotionKey>& all, int index, size_t number) {
        if (index < 0) return CurvePoint{std::min(0.0f, all.front().at - 1e-3f), 0.0f, false};
        if (index >= int(all.size())) return CurvePoint{2.0f, all.back().shift[number], false};
        const EnemyMotionKey& key = all[size_t(index)];
        const bool lands = std::any_of(clip.impacts.begin(), clip.impacts.end(), [&](float impact) { return std::abs(impact - key.at) < SAME_MOMENT; });
        return CurvePoint{key.at, key.shift[number], lands};
    });
}

const EnemyClip* deathOf(const EnemyMotions* motions, const CharacterState& state) {
    return motions && state.action == Action::Death && !motions->death.empty() ? &motions->death : nullptr;
}

PartShift shapeInDeath(const EnemyMotions* motions, const CharacterState& state) {
    const EnemyClip* death = deathOf(motions, state);
    return death ? shiftOnce(*death, MotionPart::Shape, state.actionTime / death->seconds) : PartShift{};
}

CharacterState bodyBeneath(const EnemyMotions* motions, const CharacterState& state) {
    if (!deathOf(motions, state)) return state;
    CharacterState standing = state;
    standing.action = Action::None;
    standing.actionTime = 0;
    standing.time = state.time - state.actionTime;
    standing.velocity = {0, 0};
    standing.airborne = standing.boosting = false;
    standing.wings = 0;
    return standing;
}

SkillPose clipPose(const EnemyClip& clip, float seconds) {
    SkillPose pose;
    const SkillAnimTiming& timing = skillAnimTiming(clip.anim);
    if (seconds < 0 || seconds > timing.length) return pose;
    const auto loose = [&](MotionPart part) { return shiftDuring(clip, part, seconds - lateBy(clip, part, seconds)); };
    const PartShift torso = loose(MotionPart::Torso), head = loose(MotionPart::Head), right = loose(MotionPart::RightArm), left = loose(MotionPart::LeftArm);
    const PartShift stand = shiftDuring(clip, MotionPart::Stand, seconds), legs = shiftDuring(clip, MotionPart::Legs, seconds);
    const float held = bump(0.0f, FADE_IN, timing.length - std::min(FADE_OUT, 0.5f * (timing.length - timing.release)), timing.length, seconds);
    pose.weight = held;
    pose.rightWeight = clip.moves(MotionPart::RightArm) ? held : 0.0f;
    pose.leftWeight = clip.moves(MotionPart::LeftArm) ? held : 0.0f;
    pose.spinePitch = torso[0], pose.chestYaw = torso[1], pose.spineRoll = torso[2];
    pose.headPitch = head[0];
    pose.rFwd = right[0], pose.rOut = right[1], pose.rElbow = std::max(0.0f, right[2]), pose.rTwist = right[3];
    pose.lFwd = left[0], pose.lOut = left[1], pose.lElbow = std::max(0.0f, left[2]);
    pose.drop = stand[0], pose.lunge = stand[1], pose.side = stand[2], pose.hop = std::max(0.0f, stand[3]), pose.spin = stand[4], pose.pelvisPitch = stand[5];
    pose.footFwd[0] = legs[0], pose.footFwd[1] = legs[1];
    pose.footSide[0] = legs[2], pose.footSide[1] = -legs[2];
    pose.footLift[0] = std::max(0.0f, legs[3]), pose.footLift[1] = std::max(0.0f, legs[4]);
    pose.legOverride = legsFree(pose, clip, timing, seconds);
    return pose;
}

SkillPose enemySkillPose(const CharacterState& state) {
    const EnemyClip* clip = clipOf(state);
    return clip ? clipPose(*clip, state.actionTime) : enemySkillPose(state.skillAnim, state.actionTime);
}

RestingShift restingShift(const EnemyMotions& motions, const CharacterState& state) {
    RestingShift sum;
    const float still = stillness(state), free = freeOfActions(state);
    const float round = state.time / motions.idle.seconds + wholeRounds(float(state.seed % 1024) * GOLDEN);
    const float step = state.walkPhase;
    const EnemyClip* clip = clipOf(state);
    const EnemyClip* death = deathOf(&motions, state);
    const float hitTime = state.action == Action::Hit ? state.actionTime / animActionLength(state) : 1.0f;
    const PartShift headShift = clip ? shiftDuring(*clip, MotionPart::Head, state.actionTime - lateBy(*clip, MotionPart::Head, state.actionTime)) : PartShift{};
    for (size_t part = 0; part < MOTION_PARTS; ++part) {
        const float late = CALM_LATENESS * lateSeconds(MotionPart(part));
        add(sum, shiftInLoop(motions.idle, MotionPart(part), round - late / motions.idle.seconds), part, still * free);
        add(sum, shiftInLoop(motions.walk, MotionPart(part), step), part, (1.0f - still) * free);
        if (death) add(sum, shiftOnce(*death, MotionPart(part), state.actionTime / death->seconds), part, 1.0f);
        if (hitTime < 1.0f) add(sum, shiftInLoop(motions.hit, MotionPart(part), hitTime), part, bump(0.0f, 0.08f, 0.6f, 1.0f, hitTime));
        if (clip && MotionPart(part) == MotionPart::Head) add(sum, {0, headShift[1], headShift[2]}, part, 1.0f);
    }
    return sum;
}

}
