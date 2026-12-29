#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/enemy_rig.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/titan_motion.hpp"
#include "game/sim/character.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/enemy_motion.hpp"
#include "game/sim/npc_anim.hpp"
#include "test.hpp"

using namespace mm;

namespace {
constexpr float FRAME = 1.0f / 60.0f, DEGREES = 180.0f / PI;
constexpr float STILL_RATE = 2.5f, DEAD_RANGE = 2.0f, SETTLE_SECONDS = 1.5f, IDLE_SECONDS = 12.0f;

Heightfield flatGround() {
    Heightfield hf;
    hf.plateau.x0 = hf.plateau.z0 = -400.0f;
    hf.plateau.x1 = hf.plateau.z1 = 400.0f;
    hf.plateau.height = 10.0f;
    hf.plateau.blend = 20.0f;
    return hf;
}

struct Joints {
    std::vector<std::string> names;
    std::vector<int> parents;
};

struct Looseness {
    float still = 0, block = 0, spread = 0;
    std::string dead;
};

Quat turnOf(const Mat4& from, const Mat4& to) {
    const Mat4 local = from.inverse() * to;
    Vec3 axes[3];
    for (size_t c = 0; c < 3; ++c) axes[c] = normalize(Vec3{local.m[c * 4], local.m[c * 4 + 1], local.m[c * 4 + 2]});
    const float trace = axes[0].x + axes[1].y + axes[2].z;
    const float w = std::sqrt(std::max(0.0f, 1.0f + trace)) * 0.5f, k = 0.25f / std::max(w, 1e-3f);
    return {(axes[1].z - axes[2].y) * k, (axes[2].x - axes[0].z) * k, (axes[0].y - axes[1].x) * k, w};
}

float degreesBetween(const Quat& a, const Quat& b) {
    const float d = std::abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w);
    return 2.0f * std::acos(std::min(1.0f, d)) * DEGREES;
}

float alike(const std::vector<float>& a, const std::vector<float>& b) {
    float ma = 0, mb = 0, ab = 0, aa = 0, bb = 0;
    for (size_t i = 0; i < a.size(); ++i) ma += a[i], mb += b[i];
    ma /= float(a.size()), mb /= float(b.size());
    for (size_t i = 0; i < a.size(); ++i) ab += (a[i] - ma) * (b[i] - mb), aa += (a[i] - ma) * (a[i] - ma), bb += (b[i] - mb) * (b[i] - mb);
    return aa > 1e-3f && bb > 1e-3f ? ab / std::sqrt(aa * bb) : 0.0f;
}

Looseness measured(const Joints& joints, const std::vector<std::vector<Mat4>>& frames) {
    const size_t count = joints.names.size();
    std::vector<std::vector<float>> rates(count);
    std::vector<float> widest(count, 0), peak(count, 0);
    Looseness result;
    for (size_t j = 0; j < count; ++j) {
        const auto local = [&](size_t f) { return turnOf(joints.parents[j] < 0 ? Mat4{} : frames[f][size_t(joints.parents[j])], frames[f][j]); };
        const Quat first = local(0);
        Quat last = first;
        for (size_t f = 1; f < frames.size(); ++f) {
            const Quat now = local(f);
            rates[j].push_back(degreesBetween(last, now) / FRAME);
            widest[j] = std::max(widest[j], degreesBetween(first, now));
            last = now;
        }
        peak[j] = float(std::max_element(rates[j].begin(), rates[j].end()) - rates[j].begin()) * FRAME * 1000.0f;
        if (widest[j] < DEAD_RANGE) result.dead += (result.dead.empty() ? "" : "+") + joints.names[j];
    }
    size_t still = 0;
    for (size_t f = 0; f + 1 < frames.size(); ++f) {
        float sum = 0;
        for (size_t j = 0; j < count; ++j) sum += rates[j][f];
        still += sum / float(count) < STILL_RATE;
    }
    result.still = float(still) / float(frames.size() - 1);
    float pairs = 0, mean = 0, moving = 0;
    for (size_t j = 0; j < count; ++j) {
        if (widest[j] < 6.0f) continue;
        mean += peak[j], moving += 1;
        for (size_t k = j + 1; k < count; ++k)
            if (widest[k] >= 6.0f) result.block += std::max(0.0f, alike(rates[j], rates[k])), pairs += 1;
    }
    result.block /= std::max(1.0f, pairs), mean /= std::max(1.0f, moving);
    for (size_t j = 0; j < count; ++j)
        if (widest[j] >= 6.0f) result.spread += (peak[j] - mean) * (peak[j] - mean);
    result.spread = std::sqrt(result.spread / std::max(1.0f, moving));
    return result;
}

struct Reading {
    std::string who, what;
    Looseness looseness;
};

void report(const char* group, const std::string& who, const std::string& what, const Looseness& l) {
    std::printf("STEIF;%s;%s;%s;%.2f;%.2f;%.0f;%s\n", group, who.c_str(), what.c_str(), l.still, l.block, l.spread, l.dead.c_str());
}

bool matters(const std::string& name) {
    for (const char* part : {"pelvis", "spine", "chest", "neck", "head", "shoulder", "clavicle", "upper", "fore", "hand"})
        if (name.starts_with(part)) return true;
    return false;
}

struct Stage {
    Heightfield field = flatGround();
    game::Ground ground;
    game::HumanoidAnimator animator;
    Stage() { ground.hf = &field; }
};

using Body = std::function<void(const game::CharacterState&, const Pose&, const Mat4&, std::vector<Mat4>&)>;

std::vector<std::vector<Mat4>> filmed(const Stage& stage, game::CharacterState s, float seconds, const Body& body, const std::vector<size_t>& kept) {
    std::vector<std::vector<Mat4>> frames;
    const game::Action action = s.action;
    s.action = game::Action::None;
    Pose pose;
    Mat4 root;
    std::vector<Mat4> world;
    for (float t = -SETTLE_SECONDS; t < seconds; t += FRAME) {
        s.time += FRAME;
        if (t >= 0) s.action = action, s.actionTime = t;
        game::stepAnimation(s, FRAME, &stage.ground);
        if (t < 0) continue;
        stage.animator.evaluate(s, stage.ground, pose, root);
        body(s, pose, root, world);
        std::vector<Mat4> frame;
        for (const size_t j : kept) frame.push_back(world[j]);
        frames.push_back(std::move(frame));
    }
    return frames;
}

struct Kept {
    Joints joints;
    std::vector<size_t> from;
};

template <typename Bones>
Kept keptOf(const Bones& bones) {
    Kept kept;
    std::vector<int> place(bones.size(), -1);
    for (size_t i = 0; i < bones.size(); ++i) {
        if (!matters(bones[i].name)) continue;
        int parent = bones[i].parent;
        while (parent >= 0 && place[size_t(parent)] < 0) parent = bones[size_t(parent)].parent;
        place[i] = int(kept.from.size());
        kept.joints.names.push_back(bones[i].name);
        kept.joints.parents.push_back(parent < 0 ? -1 : place[size_t(parent)]);
        kept.from.push_back(i);
    }
    return kept;
}

void measureHeroes(const Stage& stage, std::vector<Reading>& readings) {
    const game::Weapon weapons[] = {game::Weapon::Sabre, game::Weapon::LanternStaff, game::Weapon::Cleaver, game::Weapon::Rifle, game::Weapon::GreatKatana};
    const game::Offhand offhands[] = {game::Offhand::TowerShield, game::Offhand::None, game::Offhand::Cleaver, game::Offhand::None, game::Offhand::None};
    const Skeleton& skel = game::humanoidRig().skel;
    const Kept kept = keptOf(skel.bones());
    const Body body = [&](const game::CharacterState&, const Pose& pose, const Mat4& root, std::vector<Mat4>& world) { computeWorld(skel, pose, root, world); };
    for (size_t c = 0; c < std::size(weapons); ++c) {
        const game::ClassDef& cls = game::classDef(game::ClassId(c));
        game::CharacterState s;
        s.weapon = uint8_t(weapons[c]), s.offhand = uint8_t(offhands[c]), s.attackStyle = cls.attackStyle, s.seed = 7;
        readings.push_back({cls.name, "ruhe", measured(kept.joints, filmed(stage, s, IDLE_SECONDS, body, kept.from))});
        s.weaponDrawn = 1;
        readings.push_back({cls.name, "kampfruhe", measured(kept.joints, filmed(stage, s, IDLE_SECONDS, body, kept.from))});
        const game::Action swings[] = {game::Action::Attack1, game::Action::Attack2, game::Action::Attack3, game::Action::Attack3};
        for (int step = 0; step < 4; ++step) {
            s.action = swings[step], s.attackStep = uint8_t(step);
            if (step == 3 && cls.attackStyle != game::AttackStyle::DualCleaver) break;
            readings.push_back({cls.name, "schlag" + std::to_string(step + 1), measured(kept.joints, filmed(stage, s, game::animActionLength(s), body, kept.from))});
        }
        s.action = game::Action::Skill;
        for (const auto& skill : cls.skills) {
            s.ability = skill.id;
            readings.push_back({cls.name, skill.name, measured(kept.joints, filmed(stage, s, skill.length, body, kept.from))});
        }
    }
}

void measureEnemies(const Stage& stage) {
    for (const game::EnemyDef& e : game::enemyCatalog().enemies) {
        GlbAsset asset;
        if (!e.motions || !loadGlbAsset(game::resolveAssetPath(e.model), asset)) continue;
        const game::EnemyRig rig = game::buildEnemyRig(asset.skins.front());
        const Kept kept = keptOf(rig.joints);
        const Body body = [&](const game::CharacterState& s, const Pose& pose, const Mat4& root, std::vector<Mat4>& world) { game::poseEnemy(rig, e, s, pose, root, world); };
        game::CharacterState s;
        s.scale = e.scale, s.weaponDrawn = 1, s.seed = 7;
        report("Gegner", e.id, "ruhe", measured(kept.joints, filmed(stage, s, IDLE_SECONDS, body, kept.from)));
        s.action = game::Action::Skill;
        std::vector<const game::EnemyClip*> clips{&e.motions->alarm};
        for (const game::EnemyClip& clip : e.motions->abilities) clips.push_back(&clip);
        for (const game::EnemyClip* clip : clips) {
            s.clip = clip, s.skillAnim = clip->anim;
            report("Gegner", e.id, clip->name, measured(kept.joints, filmed(stage, s, game::skillAnimTiming(clip->anim).length, body, kept.from)));
        }
    }
}

void measureTownsfolk(const Stage& stage) {
    const char* names[] = {"stehen", "sitzen", "verkaufen", "tragen", "ducken", "winken", "laterne", "kaempfen", "liegen", "umsehen", "haemmern"};
    const Skeleton& skel = game::humanoidRig().skel;
    const Kept kept = keptOf(skel.bones());
    for (size_t posture = 0; posture < std::size(names); ++posture) {
        game::NpcPoseInput in;
        in.posture = game::NpcPosture(posture), in.seed = 7, in.ground = &stage.ground;
        std::vector<std::vector<Mat4>> frames;
        Pose pose;
        Mat4 root;
        std::vector<Mat4> world;
        for (float t = 0; t < IDLE_SECONDS; t += FRAME) {
            in.time = in.postureTime = t;
            game::evaluateNpcPose(in, pose, root);
            computeWorld(skel, pose, root, world);
            std::vector<Mat4> frame;
            for (const size_t j : kept.from) frame.push_back(world[j]);
            frames.push_back(std::move(frame));
        }
        report("Buerger", "mensch", names[posture], measured(kept.joints, frames));
    }
}

void measureTitans() {
    constexpr float TITAN_STILL = 0.4f, LOUD = 1.5f;
    for (const game::DistrictDef& district : game::districtCatalog().districts) {
        std::vector<std::string> problems;
        const game::TitanClips clips = game::loadTitanClips(game::resolveAssetDir("anims/titans"), district.colossus, problems);
        const int pieces = int(district.colossus.figure.size());
        const auto shown = [&](const game::TitanClip& clip, size_t i, float t) { return game::looseShiftAt(clip, clip.tracks[i], clip.tracks[i].piece == pieces, t); };
        for (const game::TitanClip& clip : clips.clips) {
            std::vector<std::vector<float>> rates(clip.tracks.size());
            for (float t = -clip.windup; t + FRAME < clip.ends; t += FRAME)
                for (size_t i = 0; i < clip.tracks.size(); ++i) {
                    const game::PieceShift a = shown(clip, i, t), b = shown(clip, i, t + FRAME);
                    rates[i].push_back(length(b.turn - a.turn) * DEGREES / FRAME + length(b.move - a.move) * 2.0f / FRAME);
                }
            Looseness l;
            size_t still = 0;
            const size_t frames = rates.empty() ? 0 : rates.front().size();
            for (size_t f = 0; f < frames; ++f) {
                float most = 0;
                for (const auto& r : rates) most = std::max(most, r[f]);
                still += most < TITAN_STILL;
            }
            l.still = float(still) / float(std::max<size_t>(1, frames));
            float pairs = 0;
            for (size_t i = 0; i < rates.size(); ++i)
                for (size_t k = i + 1; k < rates.size(); ++k)
                    if (*std::max_element(rates[i].begin(), rates[i].end()) > LOUD && *std::max_element(rates[k].begin(), rates[k].end()) > LOUD) l.block += std::max(0.0f, alike(rates[i], rates[k])), pairs += 1;
            l.block /= std::max(1.0f, pairs), l.spread = float(rates.size());
            report("Titan", district.colossus.name, clip.name, l);
        }
    }
}
}

TEST("Animation: Messprotokoll der Steifheit (nur mit MM_STEIF)") {
    if (!std::getenv("MM_STEIF")) return;
    const Stage stage;
    std::vector<Reading> heroes;
    measureHeroes(stage, heroes);
    for (const Reading& r : heroes) report("Held", r.who, r.what, r.looseness);
    measureEnemies(stage);
    measureTownsfolk(stage);
    measureTitans();
}

TEST("Animation: kein Held steht mit gezogener Waffe starr, und Haende wie Schultern gehen im Kampf mit") {
    const Stage stage;
    std::vector<Reading> readings;
    measureHeroes(stage, readings);
    CHECK(!readings.empty());
    for (const Reading& r : readings) {
        const bool frozen = r.what == "kampfruhe" && r.looseness.still > 0.7f, stiffWrist = r.what != "ruhe" && r.looseness.dead.find("hand_r") != std::string::npos;
        if (frozen || stiffWrist) std::printf("        steif: %s %s\n", r.who.c_str(), r.what.c_str());
        CHECK(!frozen);
        CHECK(!stiffWrist);
    }
}

TEST("Titanen: ihre Teile bewegen sich nacheinander und treffen doch im selben Augenblick") {
    int apart = 0, all = 0;
    for (const game::DistrictDef& district : game::districtCatalog().districts) {
        std::vector<std::string> problems;
        const game::TitanClips clips = game::loadTitanClips(game::resolveAssetDir("anims/titans"), district.colossus, problems);
        for (const game::TitanClip& clip : clips.clips) {
            for (const game::MotionTrack& track : clip.tracks) {
                if (track.piece == int(district.colossus.figure.size())) continue;
                float most = 0;
                for (float t = -clip.windup; t < clip.ends; t += FRAME) most = std::max(most, length(game::looseShiftAt(clip, track, false, t).turn - game::shiftAt(track, t).turn));
                ++all, apart += most > 0.005f;
                if (clip.blows.empty()) continue;
                const float first = clip.blows.front();
                CHECK_NEAR(length(game::looseShiftAt(clip, track, false, first).turn - game::shiftAt(track, first).turn), 0.0f, 1e-3f);
            }
        }
    }
    CHECK(apart * 10 > all * 7);
}
