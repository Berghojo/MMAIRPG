#include "game/content/titan_motion.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "game/content/json_reader.hpp"
#include "game/content/motion_curve.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float DEGREES = 3.14159265f / 180.0f;
constexpr float SAME_MOMENT = 1e-3f, LONGEST_CLIP = 14.0f, WIDEST_TURN = 200.0f, WIDEST_MOVE = 30.0f;
constexpr size_t KEY_NUMBERS = 7;
constexpr float CALM_AFTER = 0.8f, FIRST_LATE = 0.12f, NEXT_LATE = 0.09f, SHUDDER = 0.028f, SHUDDER_DECAY = 3.2f, SHUDDER_RATE = 11.0f;
constexpr int LATE_STEPS = 4;

float smooth(float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

PieceShift mixed(const PieceShift& a, const PieceShift& b, float share) {
    return {a.turn + (b.turn - a.turn) * share, a.move + (b.move - a.move) * share};
}

struct Neighbours {
    const MotionKey *before, *from, *to, *after;
};

float eased(const Neighbours& n, float at, float Vec3::* axis, Vec3 PieceShift::* part) {
    const auto point = [&](const MotionKey* key) { return CurvePoint{key->at, key->shift.*part.*axis, key->blow}; };
    return curveBetween(point(n.before), point(n.from), point(n.to), point(n.after), at);
}

bool readKey(const JsonVal& value, MotionKey& key) {
    if (value.arr.size() < 2 || value.arr.size() > KEY_NUMBERS) return false;
    float numbers[KEY_NUMBERS]{};
    for (size_t i = 0; i < value.arr.size(); ++i) {
        if (value.arr[i].kind != JsonVal::Num) return false;
        numbers[i] = value.arr[i].asFloat();
        const float most = i == 0 ? LONGEST_CLIP : i < 4 ? WIDEST_TURN : WIDEST_MOVE;
        if (std::abs(numbers[i]) > most) return false;
    }
    key.at = numbers[0];
    key.shift = {Vec3{numbers[1], numbers[2], numbers[3]} * DEGREES, {numbers[4], numbers[5], numbers[6]}};
    return true;
}

bool readTrack(const JsonVal& value, const TitanClip& clip, MotionTrack& track) {
    track.keys.push_back({-clip.windup, {}});
    for (const JsonVal& entry : value.arr) {
        MotionKey key;
        if (!readKey(entry, key)) return false;
        if (key.at < 0) key.at *= clip.windup;
        if (key.at <= track.keys.back().at || key.at >= clip.ends) return false;
        key.blow = std::any_of(clip.blows.begin(), clip.blows.end(), [&](float blow) { return std::abs(blow - key.at) < SAME_MOMENT; });
        track.keys.push_back(key);
    }
    track.keys.push_back({clip.ends, {}});
    return !value.arr.empty();
}

int pieceNamed(const ColossalDef& titan, const std::string& name) { return name == TITAN_BODY ? int(titan.figure.size()) : indexOfId(titan.figure, name); }
}

const TitanClip* TitanClips::find(const std::string& name) const {
    const auto found = std::find_if(clips.begin(), clips.end(), [&](const TitanClip& clip) { return clip.name == name; });
    return found == clips.end() ? nullptr : &*found;
}

TitanClips readTitanClips(const JsonVal& root, const std::string& where, const ColossalDef& titan, std::vector<std::string>& problems) {
    TitanClips read;
    for (const auto& [name, value] : root.obj) {
        const JsonReader r(value, where + "." + name, problems);
        TitanClip clip;
        clip.name = name;
        r.number("ends", clip.ends, 0.5f, LONGEST_CLIP, true);
        r.number("weight", clip.weight, 0.0f, 1.0f);
        const int attack = indexOfId(titan.attacks, name);
        if (attack >= 0) clip.windup = titan.attacks[size_t(attack)].windup;
        else if (std::find(std::begin(TITAN_BEARING), std::end(TITAN_BEARING), name) == std::end(TITAN_BEARING)) r.complain("diesen Angriff gibt es nicht");
        if (const JsonVal* blows = value.get("blows"))
            for (const JsonVal& blow : blows->arr) clip.blows.push_back(blow.asFloat());
        const JsonVal* tracks = value.get("tracks");
        if (!tracks || tracks->obj.empty()) r.complain("'tracks' fehlt");
        else
            for (const auto& [piece, keys] : tracks->obj) {
                MotionTrack track;
                track.piece = pieceNamed(titan, piece);
                if (track.piece < 0) r.complain("unbekanntes Teil '" + piece + "'");
                else if (!readTrack(keys, clip, track)) r.complain("'" + piece + "' braucht steigende Zeiten [t, x, y, z, dx, dy, dz] ueber -1 (Anteil am Ausholen) bis unter 'ends' (Sekunden nach dem Schlag)");
                else clip.tracks.push_back(std::move(track));
            }
        read.clips.push_back(std::move(clip));
    }
    return read;
}

TitanClips loadTitanClips(const std::string& directory, const ColossalDef& titan, std::vector<std::string>& problems) {
    const std::filesystem::path path = std::filesystem::path(directory) / (titan.id + ".json");
    std::ifstream file(path, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    JsonVal root;
    if (!file.is_open() || !parseJson(text, root)) {
        problems.push_back(path.string() + ": nicht lesbar");
        return {};
    }
    return readTitanClips(root, titan.id, titan, problems);
}

PieceShift shiftAt(const MotionTrack& track, float at) {
    const std::vector<MotionKey>& keys = track.keys;
    if (keys.empty() || at <= keys.front().at || at >= keys.back().at) return {};
    const size_t to = size_t(std::upper_bound(keys.begin(), keys.end(), at, [](float t, const MotionKey& key) { return t < key.at; }) - keys.begin());
    const size_t from = to - 1;
    const Neighbours n{&keys[from > 0 ? from - 1 : 0], &keys[from], &keys[to], &keys[std::min(to + 1, keys.size() - 1)]};
    const auto along = [&](Vec3 PieceShift::* part) { return Vec3{eased(n, at, &Vec3::x, part), eased(n, at, &Vec3::y, part), eased(n, at, &Vec3::z, part)}; };
    return {along(&PieceShift::turn), along(&PieceShift::move)};
}

PieceShift looseShiftAt(const TitanClip& clip, const MotionTrack& track, bool body, float at) {
    if (body) return shiftAt(track, at);
    float nearest = CALM_AFTER, since = -1;
    for (const float blow : clip.blows) {
        nearest = std::min(nearest, std::abs(at - blow));
        if (at >= blow) since = at - blow;
    }
    const float late = (FIRST_LATE + NEXT_LATE * float(track.piece % LATE_STEPS)) * smooth(nearest / CALM_AFTER) * smooth((clip.ends - at) / CALM_AFTER);
    PieceShift shift = shiftAt(track, at - late);
    if (since < 0) return shift;
    const float ring = clip.weight * SHUDDER * std::exp(-since * SHUDDER_DECAY) * std::sin(since * (SHUDDER_RATE + float(track.piece % LATE_STEPS)));
    shift.turn = shift.turn + Vec3{ring, 0, 0.5f * ring};
    return shift;
}

Mat4 shifted(const PieceShift& shift) {
    return Mat4::translate(shift.move) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, shift.turn.y)) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, shift.turn.x)) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, shift.turn.z));
}

void TitanMotion::show(const TitanClip* clip, int take, float at, float dt) {
    if (clip != clip_ || take != take_) {
        left_ = shown_;
        clip_ = clip, take_ = take;
        blended_ = 0;
    }
    blended_ = std::min(BLEND_SECONDS, blended_ + dt);
    const float fresh = smooth(blended_ / BLEND_SECONDS);
    for (size_t i = 0; i < shown_.size(); ++i) shown_[i] = mixed(left_[i], {}, fresh);
    if (clip)
        for (const MotionTrack& track : clip->tracks) shown_[size_t(track.piece)] = mixed(left_[size_t(track.piece)], looseShiftAt(*clip, track, size_t(track.piece) + 1 == shown_.size(), at), fresh);
    drawn_ = shown_;
}

void TitanMotion::jolt(const TitanClip* clip, float at) {
    if (!clip) return;
    for (const MotionTrack& track : clip->tracks) {
        const PieceShift jolted = shiftAt(track, at);
        PieceShift& piece = drawn_[size_t(track.piece)];
        piece = {piece.turn + jolted.turn, piece.move + jolted.move};
    }
}

}
