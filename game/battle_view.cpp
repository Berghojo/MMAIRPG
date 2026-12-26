#include <algorithm>
#include <cmath>
#include <limits>

#include "game/content/relic_looks.hpp"
#include "game/game.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float AFTERIMAGE_SECONDS = 0.36f, AFTERIMAGE_METRES = 0.75f, AFTERIMAGE_CLEARANCE = 0.55f;
constexpr float RUSH_METRES = 2.0f;
constexpr float CHEST_HEIGHT = 1.25f;
constexpr int MAIN_HAND = 1, OFF_HAND = 0;

int handOf(uint8_t held) { return held == 2 ? OFF_HAND : MAIN_HAND; }

bool belowBone(const Skeleton& skeleton, int bone, int ancestor) {
    while (bone >= 0 && bone != ancestor) bone = skeleton.bones()[size_t(bone)].parent;
    return bone == ancestor;
}

}  // namespace

bool Game::dramatic(const Actor& a) const { return !opts_.studio && showcase_ < 0 && a.id == shownSim().player().id; }

bool Game::showsMagic(const Actor& a) const { return opts_.studio || showcase_ >= 0 || a.faction != Faction::Player || a.id == shownSim().player().id; }

float Game::heroRush() const {
    const Actor& hero = shownSim().player();
    if (hero.anim.diving) return 0.75f;
    if (hero.anim.action == Action::Dodge) return 0.8f;
    const SkillDef* ability = runningAbility(hero);
    const MotionDef* travel = ability ? movingStage(*ability, hero.ability.time) : nullptr;
    return travel && travel->distance >= RUSH_METRES ? 1.0f : 0.0f;
}

void Game::hearDrama(const CombatEvent& e) {
    const Actor& hero = shownSim().player();
    if (!dramatic(hero)) return;
    if (e.type == CombatEvent::Swing && e.attacker == hero.id && e.style != AttackStyle::Rifle) prepareStroke(hero);
    const std::optional<DramaCue> cue = dramaCueOf(e, hero);
    if (!cue || !drama_.strike(*cue, e.where, heroInk(hero.cls))) return;
    constexpr float IMPACT_HOLD = 0.1f;
    hitStop(hero.id, IMPACT_HOLD);
    hitStop(e.type == CombatEvent::PerfectDodge ? e.attacker : e.target, IMPACT_HOLD);
    if (!mixer_.enabled()) return;
    PlayParams deep;
    deep.gain = 0.75f, deep.pitch = 0.55f, deep.priority = 3, deep.duck = blowDuck(true, false);
    mixer_.play(int(Sfx::HitCritical), e.where, deep);
}

void Game::prepareStroke(const Actor& hero) {
    static const HumanoidAnimator animator;
    thread_local Pose pose;
    constexpr float AROUND_BLOW = 0.085f, HEAD_START = 0.05f;
    const float strike = animStrikeTime(hero.anim);
    if (strike < 0 || !drama_.drawsBrush()) return;
    CharacterState anim = hero.anim;
    anim.scale *= heightOf(hero);
    const Model& model = modelOf(hero);
    anim.stowReach = int(model.reach);
    std::array<SwingPath, 2> paths;
    std::array<float, 2> longest{};
    for (size_t moment = 0; moment < 3; ++moment) {
        Mat4 root;
        anim.actionTime = std::max(0.0f, strike + (float(moment) - 1) * AROUND_BLOW);
        animator.evaluate(anim, shownSim().ground(), pose, root);
        computeWorld(model.skel, pose, root, boneScratch_);
        std::array<float, 2> reach{};
        for (const Part& p : model.rigid) {
            if (!heldInHand(p.hand) || p.motion != 0) continue;
            const size_t hand = size_t(handOf(p.hand));
            const MeshHandle& mesh = p.mesh[0];
            const float out = std::abs(mesh.center.z) + mesh.radius;
            if (out <= reach[hand]) continue;
            reach[hand] = out;
            const float end = mesh.center.z >= 0 ? mesh.center.z + mesh.radius : mesh.center.z - mesh.radius;
            paths[hand].tip[moment] = (boneScratch_[size_t(p.bone)] * p.local).transformPoint({mesh.center.x, mesh.center.y, end});
        }
        for (size_t hand = 0; hand < 2; ++hand) longest[hand] = std::max(longest[hand], reach[hand]);
    }
    const auto travelled = [&](size_t hand) {
        const std::array<Vec3, 3>& tip = paths[hand].tip;
        return longest[hand] > 0 ? length(tip[1] - tip[0]) + length(tip[2] - tip[1]) : 0.0f;
    };
    swingHand_ = travelled(OFF_HAND) > travelled(MAIN_HAND) ? OFF_HAND : MAIN_HAND;
    SwingPath& path = paths[size_t(swingHand_)];
    path.pivot = hero.anim.pos + Vec3{0, CHEST_HEIGHT * anim.scale, 0};
    if (longest[size_t(swingHand_)] <= 0) return;
    if (const std::optional<EffectShape> stroke = brushStroke(path, heroInk(hero.cls))) strokes_.push_back({*stroke, HEAD_START - strike});
}

void Game::addStrokes(float dt) {
    const Actor& hero = shownSim().player();
    const bool swinging = animStrikeTime(hero.anim) >= 0;
    for (LiveStroke& s : strokes_) s.age += dt;
    std::erase_if(strokes_, [&](const LiveStroke& s) { return s.age >= BRUSH_SECONDS || (s.age < 0 && !swinging); });
    for (const LiveStroke& s : strokes_) {
        if (s.age < 0) continue;
        renderer_->effects.push_back(s.shape);
        renderer_->effects.back().age = s.age / BRUSH_SECONDS;
    }
}

void Game::smearHero(const Actor& hero, float actionTime, const Skeleton& skeleton, std::vector<Mat4>& world) const {
    constexpr float ARM_STRETCH = 0.32f, BODY_STRETCH = 0.2f, HANDS_TOGETHER = 0.75f;
    if (!drama_.stretchesPoses() || !dramatic(hero)) return;
    const HumanoidRig& rig = humanoidRig();
    if (const float smear = smearAt(actionTime, animStrikeTime(hero.anim)); smear > 0) {
        const size_t main = size_t(swingHand_);
        const Vec3 shoulder = world[size_t(rig.upperArm[main])].transformPoint({0, 0, 0}), hand = world[size_t(rig.hand[main])].transformPoint({0, 0, 0});
        const Vec3 other = world[size_t(rig.hand[1 - main])].transformPoint({0, 0, 0});
        if (length(hand - shoulder) < 0.05f) return;
        const Mat4 stretch = stretchAlong(shoulder, hand - shoulder, 1 + ARM_STRETCH * smear);
        const bool bothHands = length(other - hand) < HANDS_TOGETHER;
        for (size_t bone = 0; bone < world.size(); ++bone)
            if (belowBone(skeleton, int(bone), rig.upperArm[main]) || (bothHands && belowBone(skeleton, int(bone), rig.upperArm[1 - main]))) world[bone] = stretch * world[bone];
        return;
    }
    const SkillDef* ability = runningAbility(hero);
    const MotionDef* travel = ability ? movingStage(*ability, hero.ability.time) : nullptr;
    const Vec2 way = hero.ability.direction;
    if (!travel || travel->distance < RUSH_METRES || travel->mode == MotionMode::Teleport || length(way) < 0.1f) return;
    const float through = std::clamp((hero.ability.time - travel->start) / std::max(travel->end - travel->start, 0.01f), 0.0f, 1.0f);
    const Mat4 stretch = stretchAlong(hero.anim.pos, {way.x, 0, way.y}, 1 + BODY_STRETCH * std::sin(through * PI));
    for (Mat4& bone : world) bone = stretch * bone;
}

void Game::leaveAfterimage(const Actor& hero, size_t firstInstance, int boneBase) {
    if (!drama_.drawsAfterimages() || !dramatic(hero)) return;
    const bool rushing = !hero.anim.diving && heroRush() > 0;
    if (!rushing && !drama_.evading()) return;
    const float moved = length(hero.anim.pos - lastAfterimage_);
    if (moved < AFTERIMAGE_METRES) return;
    lastAfterimage_ = hero.anim.pos;
    Afterimage& image = *std::max_element(afterimages_.begin(), afterimages_.end(), [](const Afterimage& a, const Afterimage& b) { return a.age < b.age; });
    image.age = 0;
    image.at = hero.anim.pos;
    image.ink = heroInk(hero.cls);
    image.bones.assign(renderer_->bones.begin() + boneBase, renderer_->bones.end());
    image.pieces.assign(dynamic_.begin() + std::ptrdiff_t(firstInstance), dynamic_.end());
    for (DynamicInstance& piece : image.pieces) {
        if (piece.shadowMesh.indexCount > 0) piece.mesh = piece.shadowMesh;
        piece.castsShadow = false;
        piece.material = AFTERIMAGE_MATERIAL;
        piece.albedo = image.ink;
        piece.detailLayer = piece.surfaceLayer = -1;
        piece.pieceMask = 0;
        piece.standing = Standing::Neutral;
    }
}

void Game::addAfterimages(float dt) {
    const Vec3 hero = shownSim().player().anim.pos;
    for (Afterimage& image : afterimages_) {
        image.age += dt;
        if (image.age >= AFTERIMAGE_SECONDS || length(image.at - hero) < AFTERIMAGE_CLEARANCE) continue;
        const int base = int(renderer_->bones.size());
        renderer_->bones.insert(renderer_->bones.end(), image.bones.begin(), image.bones.end());
        for (const DynamicInstance& piece : image.pieces) {
            dynamic_.push_back(piece);
            if (piece.boneBase >= 0) dynamic_.back().boneBase = base;
            dynamic_.back().emissive = 1 - image.age / AFTERIMAGE_SECONDS;
        }
    }
}

void Game::forgetDrama() {
    for (Afterimage& image : afterimages_) image.age = AFTERIMAGE_SECONDS;
    strokes_.clear();
    elementBursts_.clear();
}

void Game::advanceDrama(float dt) {
    const Actor& hero = shownSim().player();
    const bool plays = dramatic(hero) && !lookMenu_.isOpen();
    const Vec3 chest = hero.anim.pos + Vec3{0, CHEST_HEIGHT * hero.anim.scale, 0};
    drama_.advance(dt, plays ? heroRush() : 0.0f, chest);
    renderer_->drama = plays ? drama_.picture() : ScreenDrama{};
    if (opts_.heldDrama == HeldDrama::None) return;
    ScreenDrama& held = renderer_->drama;
    held.focus = chest, held.accent = heroInk(hero.cls), held.slashAngle = 0.52f;
    held.impact = opts_.heldDrama == HeldDrama::Paper ? ImpactFrame::Paper : opts_.heldDrama == HeldDrama::Ink ? ImpactFrame::Ink : ImpactFrame::None;
    held.streaks = held.blur = opts_.heldDrama == HeldDrama::Rush ? 1.0f : 0.0f;
}

void Game::chooseDrama(DramaLevel level) {
    drama_.choose(level);
    forgetDrama();
}

}  // namespace game
