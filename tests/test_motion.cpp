#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "engine/render/beaten_metal.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/death_show.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/titan_acting.hpp"
#include "game/content/titan_motion.hpp"
#include "game/sim/character.hpp"
#include "game/sim/skill_anim.hpp"
#include "test.hpp"

using namespace mm;

namespace {
constexpr float STEP = 1.0f / 120.0f, LONGEST_STEP = 0.75f;

const game::TitanClip& needed(const game::TitanClips& clips, const std::string& name) {
    const game::TitanClip* clip = clips.find(name);
    static const game::TitanClip none;
    if (!clip) std::printf("        Bewegung fehlt: %s\n", name.c_str());
    CHECK(clip != nullptr);
    return clip ? *clip : none;
}

size_t blowsOf(const game::ColossalAttackDef& attack) {
    if (attack.pattern != game::ColossalPattern::Slam) return 1;
    return static_cast<size_t>(attack.count);
}

float distanceOf(const game::PieceShift& a, const game::PieceShift& b) { return length(a.turn - b.turn) + 0.05f * length(a.move - b.move); }

float differenceOf(const game::EnemyClip& a, const game::EnemyClip& b) {
    float most = 0;
    for (int k = -9; k <= 9; ++k)
        for (size_t part = 0; part < game::MOTION_PARTS; ++part) {
            const auto secondsOf = [&](const game::EnemyClip& clip) {
                const game::SkillAnimTiming& timing = game::skillAnimTiming(clip.anim);
                const float share = float(k) / 10.0f;
                return timing.release + share * (share < 0 ? timing.release : timing.length - timing.release);
            };
            const game::PartShift x = game::shiftDuring(a, game::MotionPart(part), secondsOf(a)), y = game::shiftDuring(b, game::MotionPart(part), secondsOf(b));
            for (size_t i = 0; i < game::MOTION_NUMBERS; ++i) most = std::max(most, std::abs(x[i] - y[i]));
        }
    return most;
}

game::CharacterState playing(const game::EnemyClip& clip, float seconds) {
    game::CharacterState state;
    state.action = game::Action::Skill;
    state.skillAnim = clip.anim;
    state.clip = &clip;
    state.actionTime = seconds;
    return state;
}
}

TEST("Titanen: jeder Angriff hat eine eigene Bewegung, die im Augenblick des Schlags ankommt") {
    for (const game::DistrictDef& district : game::districtCatalog().districts) {
        const game::ColossalDef& titan = district.colossus;
        std::vector<std::string> problems;
        const game::TitanClips clips = game::loadTitanClips(game::resolveAssetDir("anims/titans"), titan, problems);
        for (const std::string& problem : problems) std::printf("        %s\n", problem.c_str());
        CHECK(problems.empty());
        for (const char* bearing : game::TITAN_BEARING) needed(clips, bearing);
        for (size_t i = 0; i < titan.attacks.size(); ++i) {
            const game::ColossalAttackDef& attack = titan.attacks[i];
            if (int(i) == titan.wake) continue;
            const game::TitanClip& clip = needed(clips, attack.id);
            CHECK_NEAR(clip.windup, attack.windup, 1e-4f);
            CHECK(!clip.blows.empty());
            const size_t slams = blowsOf(attack);
            CHECK(clip.blows.size() >= slams);
            for (size_t k = 0; k < std::min(slams, clip.blows.size()); ++k) CHECK_NEAR(clip.blows[k], game::SLAM_GAP * float(k), 1e-3f);
        }
    }
}

TEST("Titanen: Bewegungen beginnen und enden in Ruhe und springen nie") {
    for (const game::DistrictDef& district : game::districtCatalog().districts) {
        std::vector<std::string> problems;
        const game::TitanClips clips = game::loadTitanClips(game::resolveAssetDir("anims/titans"), district.colossus, problems);
        for (const game::TitanClip& clip : clips.clips)
            for (const game::MotionTrack& track : clip.tracks) {
                CHECK(distanceOf(game::shiftAt(track, -clip.windup), {}) < 1e-3f);
                CHECK(distanceOf(game::shiftAt(track, clip.ends), {}) < 1e-3f);
                game::PieceShift last = game::shiftAt(track, -clip.windup);
                for (float at = -clip.windup; at < clip.ends; at += STEP) {
                    const game::PieceShift now = game::shiftAt(track, at);
                    CHECK(distanceOf(now, last) < 0.35f);
                    last = now;
                }
            }
    }
}

TEST("Titanen: im Augenblick des Schlags steht der Koerper in der Schlaghaltung, kurz davor noch nicht") {
    for (const game::DistrictDef& district : game::districtCatalog().districts) {
        const game::ColossalDef& titan = district.colossus;
        std::vector<std::string> problems;
        const game::TitanClips clips = game::loadTitanClips(game::resolveAssetDir("anims/titans"), titan, problems);
        for (const game::TitanClip& clip : clips.clips) {
            if (clip.windup <= 0) continue;
            game::TitanMotion motion(titan.figure.size());
            float at = -clip.windup;
            for (; at < -0.1f; at += STEP) motion.show(&clip, 1, at, STEP);
            const std::vector<game::PieceShift> early = motion.shown();
            motion.show(&clip, 1, 0, 0.1f);
            float travelled = 0;
            for (const game::MotionTrack& track : clip.tracks)
                for (const game::MotionKey& key : track.keys) {
                    if (key.at != 0) continue;
                    CHECK(distanceOf(motion.shown()[size_t(track.piece)], key.shift) < 1e-3f);
                    travelled = std::max(travelled, distanceOf(early[size_t(track.piece)], key.shift));
                }
            if (travelled <= 0.05f) std::printf("        ohne Schlag: %s.%s %.3f\n", titan.id.c_str(), clip.name.c_str(), double(travelled));
            CHECK(travelled > 0.05f);
        }
    }
}

TEST("Titanen: ein neuer Angriff uebernimmt weich aus der laufenden Bewegung") {
    const game::ColossalDef& titan = game::districtCatalog().districts.front().colossus;
    std::vector<std::string> problems;
    const game::TitanClips clips = game::loadTitanClips(game::resolveAssetDir("anims/titans"), titan, problems);
    CHECK(clips.clips.size() >= 2);
    game::TitanMotion motion(titan.figure.size());
    for (float at = -1.0f; at < 0.5f; at += STEP) motion.show(&clips.clips[0], 0, at, STEP);
    const std::vector<game::PieceShift> before = motion.shown();
    motion.show(&clips.clips[1], 1, -clips.clips[1].windup, STEP);
    for (size_t i = 0; i < before.size(); ++i) CHECK(distanceOf(before[i], motion.shown()[i]) < 0.02f);
}

TEST("Titanen: jede Lage zeigt ihre eigene Bewegung, Angriffe gehen vor") {
    const game::ColossalDef& titan = game::districtCatalog().districts.front().colossus;
    std::vector<std::string> problems;
    const game::TitanClips clips = game::loadTitanClips(game::resolveAssetDir("anims/titans"), titan, problems);
    game::TitanActing acting;
    game::TitanScene scene;
    scene.body = 7;
    const auto shown = [&](float seconds = STEP) {
        std::string name;
        for (float t = 0; t < seconds; t += STEP) name = acting.choose(clips, scene, STEP).clip->name;
        return name;
    };
    CHECK_EQ(shown(), std::string(game::TITAN_IDLE));
    scene.marching = true;
    CHECK_EQ(shown(), std::string(game::TITAN_SETS_OUT));
    CHECK_EQ(shown(6), std::string(game::TITAN_WALK));
    scene.marching = false;
    CHECK_EQ(shown(), std::string(game::TITAN_ARRIVES));
    scene.attack = titan.attacks.front().id;
    scene.sinceBlow = -1;
    CHECK_EQ(shown(), scene.attack);
    scene.sinceBlow = 60;
    CHECK_EQ(shown(7), std::string(game::TITAN_IDLE));
    scene.staggered = true;
    CHECK_EQ(shown(2), std::string(game::TITAN_STAGGER));
    scene.staggered = false;
    CHECK_EQ(shown(), std::string(game::TITAN_RISES));
    scene.brokenParts = 1;
    CHECK_EQ(shown(), std::string(game::TITAN_LOSES_PART));
    scene.stage = 1;
    CHECK_EQ(shown(), std::string(game::TITAN_RAGE));
    CHECK(acting.sinceHit() > 10);
    scene.health = 0.95f;
    shown();
    CHECK(acting.sinceHit() < 0.1f);
    scene.leaving = true;
    CHECK_EQ(shown(), std::string(game::TITAN_VICTORY));
    scene.alive = false;
    CHECK_EQ(shown(), std::string(game::TITAN_DEATH));
}

TEST("Ruestung: was Haende und Kopf tragen, bleibt gerade, denn der Shader kennt ihre Knochen") {
    CHECK_EQ(game::humanoidRig().head, HEAD_BONE);
    CHECK_EQ(game::humanoidRig().hand[0], LEFT_HAND_BONE);
    CHECK_EQ(game::humanoidRig().hand[1], RIGHT_HAND_BONE);
}

TEST("Gegner: jeder hat eigene Ruhe, Gang, Treffer, Alarm und je Faehigkeit eine eigene Bewegung") {
    std::vector<std::pair<std::string, const game::EnemyClip*>> all;
    for (const game::EnemyDef& def : game::enemyCatalog().enemies) {
        CHECK(def.motions != nullptr);
        if (!def.motions) continue;
        for (const game::EnemyClip* clip : {&def.motions->idle, &def.motions->walk, &def.motions->hit, &def.motions->alarm})
            CHECK(std::any_of(clip->tracks.begin(), clip->tracks.end(), [](const auto& track) { return !track.empty(); }));
        all.emplace_back(def.id + ".alarm", &def.motions->alarm);
        for (const game::EnemyAbility& ability : def.abilities) {
            if (!ability.clip) std::printf("        Bewegung fehlt: %s.%s\n", def.id.c_str(), ability.id.c_str());
            CHECK(ability.clip != nullptr);
            if (!ability.clip) continue;
            CHECK(ability.clip->anim == ability.anim);
            all.emplace_back(def.id + "." + ability.id, ability.clip);
        }
        CHECK_EQ(def.motions->abilities.size(), def.abilities.size());
    }
    for (size_t i = 0; i < all.size(); ++i)
        for (size_t k = i + 1; k < all.size(); ++k) {
            const bool alike = differenceOf(*all[i].second, *all[k].second) < 0.12f;
            if (alike) std::printf("        zu aehnlich: %s und %s\n", all[i].first.c_str(), all[k].first.c_str());
            CHECK(!alike);
        }
}

TEST("Gegner: eigene Bewegungen sind stetig, endlich und enden neutral") {
    int jumping = 0;
    for (const game::EnemyDef& def : game::enemyCatalog().enemies) {
        if (!def.motions) continue;
        std::vector<const game::EnemyClip*> clips{&def.motions->alarm};
        for (const game::EnemyClip& clip : def.motions->abilities) clips.push_back(&clip);
        for (const game::EnemyClip* clip : clips) {
            const float ends = game::skillAnimTiming(clip->anim).length;
            game::SkillPose last = game::enemySkillPose(playing(*clip, 0));
            CHECK(last.weight < 0.01f);
            float most = 0;
            for (float t = STEP; t < ends; t += STEP) {
                const game::SkillPose now = game::enemySkillPose(playing(*clip, t));
                for (auto field : {&game::SkillPose::spinePitch, &game::SkillPose::chestYaw, &game::SkillPose::headPitch, &game::SkillPose::rFwd, &game::SkillPose::lFwd, &game::SkillPose::rElbow, &game::SkillPose::drop, &game::SkillPose::hop}) {
                    CHECK(std::isfinite(now.*field));
                    most = std::max(most, std::abs((now.*field) * now.weight - (last.*field) * last.weight));
                }
                last = now;
            }
            if (most >= LONGEST_STEP) std::printf("        springt: %s.%s %.2f\n", def.id.c_str(), clip->name.c_str(), double(most));
            jumping += most >= LONGEST_STEP;
            CHECK(last.weight < 0.1f);
            const float turns = last.spin / (2.0f * PI);
            CHECK_NEAR(turns, std::round(turns), 0.02f);
        }
    }
    CHECK_EQ(jumping, 0);
}

TEST("Gegner: Ruhe und Gang laufen ohne Naht im Kreis und weichen einer Faehigkeit") {
    for (const game::EnemyDef& def : game::enemyCatalog().enemies) {
        if (!def.motions) continue;
        for (const game::EnemyClip* clip : {&def.motions->idle, &def.motions->walk})
            for (size_t part = 0; part < game::MOTION_PARTS; ++part) {
                const game::PartShift before = game::shiftInLoop(*clip, game::MotionPart(part), 0.9999f), after = game::shiftInLoop(*clip, game::MotionPart(part), 1.0001f);
                for (size_t i = 0; i < game::MOTION_NUMBERS; ++i) CHECK_NEAR(before[i], after[i], 0.01f);
            }
        const game::EnemyAbility& ability = def.attack();
        if (!ability.clip) continue;
        game::CharacterState state = playing(*ability.clip, 0.5f * game::skillAnimTiming(ability.anim).length);
        const game::RestingShift shift = game::restingShift(*def.motions, state);
        CHECK_NEAR(shift.of(game::MotionPart::Torso, 0), 0.0f, 1e-3f);
        CHECK_NEAR(shift.of(game::MotionPart::RightArm, 0), 0.0f, 1e-3f);
    }
}

TEST("Gegner: fehlerhafte Bewegungen werden mit Fundstelle abgelehnt") {
    const auto complaints = [](const std::string& text) {
        JsonVal root;
        CHECK(parseJson(text, root));
        std::vector<std::string> problems;
        game::readEnemyMotions(root, "dieb", problems);
        return problems;
    };
    CHECK(complaints(R"({"hieb": {"rumpf": [[-0.5, 10], [0, 20, 5]]}})").empty());
    CHECK_EQ(int(complaints(R"({"hieb": {"schwanz": [[0, 1]]}})").size()), 1);
    CHECK_EQ(int(complaints(R"({"hieb": {"rumpf": [[0, 10], [-0.5, 20]]}})").size()), 1);
    CHECK_EQ(int(complaints(R"({"hieb": {"kopf": [[0, 1, 2, 3, 4]]}})").size()), 1);
    CHECK_EQ(int(complaints(R"({"ruhe": {"rumpf": [[-0.2, 5]]}})").size()), 1);
    CHECK(complaints(R"({"hieb": {"schwanz": [[0, 1]]}})").front().find("dieb.hieb") != std::string::npos);
}

TEST("Gegner: jeder stirbt auf seine Weise, ohne Sprung und mit eigenem Bild") {
    constexpr int MOMENTS = 20;
    std::vector<std::string> problems;
    const std::vector<game::EnemyDef>& all = game::enemyCatalog().enemies;
    const auto shifted = [](const game::EnemyDef& def, float share, size_t part) { return game::shiftOnce(def.motions->death, game::MotionPart(part), share); };
    for (const game::EnemyDef& def : all) {
        CHECK(def.motions && !def.motions->death.empty());
        if (!def.motions) continue;
        const game::DeathShow show = game::loadFoeDeath(game::resolveAssetDir("effects/deaths"), def.id, Element::Fire, problems);
        CHECK(show.loaded());
        for (const game::EntranceMoment& moment : show.moments) CHECK(moment.at <= def.motions->death.seconds);
        for (size_t part = 0; part < game::MOTION_PARTS; ++part)
            for (const float number : shifted(def, 0, part)) CHECK_NEAR(number, 0.0f, 1e-3f);
    }
    for (const std::string& problem : problems) std::printf("        %s\n", problem.c_str());
    CHECK(problems.empty());
    for (size_t a = 0; a < all.size(); ++a)
        for (size_t b = a + 1; b < all.size(); ++b) {
            float most = 0;
            for (int k = 0; k <= MOMENTS; ++k)
                for (size_t part = 0; part < game::MOTION_PARTS; ++part) {
                    const game::PartShift x = shifted(all[a], float(k) / MOMENTS, part), y = shifted(all[b], float(k) / MOMENTS, part);
                    for (size_t i = 0; i < game::MOTION_NUMBERS; ++i) most = std::max(most, std::abs(x[i] - y[i]));
                }
            CHECK(most > 0.5f);
        }
}

TEST("Titanen: jeder hat sein eigenes Ende und ist fort, bevor sein Koerper verschwindet") {
    for (const game::DistrictDef& district : game::districtCatalog().districts) {
        const game::ColossalDef& titan = district.colossus;
        std::vector<std::string> problems;
        const game::TitanDeath death = game::loadTitanDeath(game::resolveAssetDir("effects/deaths/titans"), titan, Element::Fire, problems);
        for (const std::string& problem : problems) std::printf("        %s\n", problem.c_str());
        CHECK(problems.empty());
        CHECK(death.loaded() && death.crash > 0);
        CHECK_NEAR(death.heightAt(0), 0.0f, 1e-4f);
        const float end = game::COLOSSAL_DEATH_SECONDS;
        CHECK(death.fadedAt(end) >= 1.0f || death.heightAt(end) < -(titan.height - 10.0f));
        for (const game::EntranceMoment& moment : death.moments) CHECK(moment.at < end);
    }
}

TEST("Titanen: ein fehlerhaftes Ende wird mit Fundstelle abgelehnt") {
    JsonVal root;
    CHECK(parseJson(R"({"sinkt": [[1, 0], [0, -5]], "ereignisse": [{"zeit": 2, "teil": "schwanz"}, {"zeit": 1}]})", root));
    std::vector<std::string> problems;
    game::readTitanDeath(root, "probe", game::districtCatalog().districts.front().colossus, Element::Fire, problems);
    CHECK_EQ(int(problems.size()), 3);
}
