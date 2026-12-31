#include <algorithm>
#include <cmath>
#include <limits>

#include "game/content/companion_bodies.hpp"
#include "game/content/current_effects.hpp"
#include "game/content/element_effects.hpp"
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

float Game::heatShown(const Actor& a) const {
    constexpr float RIPE_GLOW = 0.7f;
    if (const Actor* kindler = a.fx.ripe && a.alive() ? shownSim().find(a.fx.kindleBy) : nullptr; kindler && showsMagic(*kindler)) return std::max(RIPE_GLOW, a.fx.glow());
    const Actor* by = a.fx.blastBy ? shownSim().find(a.fx.blastBy) : nullptr;
    return !by || showsMagic(*by) ? a.fx.glow() : 0.0f;
}

float Game::iceShown(const Actor& a) const { return a.decoy.active() ? 1.0f : a.alive() ? a.fx.ice() : 0.0f; }

/** The clones of the Himmelsiegel: the hero's own body in ice, caught in the flurry again and again. */
void Game::addAirClones(const AbilityZone& zone) {
    constexpr int FIRST_CLONE_ID = -7000, IDS = 64;
    constexpr float OFFSET_EACH = 0.13f;
    const Actor* maker = shownSim().find(zone.owner);
    const SkillDef& sk = abilityDef(zone.ability, zone.build);
    if (zone.kind != ZoneKind::Clones || !maker || !showsMagic(*maker)) return;
    static Actor body;
    const float from = sk.firstEffect(), span = std::max(sk.recovery - from, 0.1f) * 0.5f;
    for (int k = 0; k < AIR_CLONES; ++k) {
        body = *maker;
        body.id = FIRST_CLONE_ID - (zone.serial * AIR_CLONES + k) % IDS;
        body.fx = {}, body.breath = 0, body.hp = body.maxHp, body.decoy.owner = maker->id;
        body.anim.pos = clonePlace(zone, k), body.anim.yaw = zone.cloneYaw[size_t(k)];
        body.anim.action = Action::Skill, body.anim.ability = sk.id, body.anim.build = sk.build, body.anim.weaponDrawn = 1;
        body.anim.airborne = true, body.anim.velocity = {};
        body.anim.actionTime = from + std::fmod(zone.time + OFFSET_EACH * float(k), span);
        addCharacter(body, lookOf(body));
    }
}

void Game::addShade(const Actor& hero) {
    constexpr int FIRST_SHADE_ID = -7200, IDS = 64;
    constexpr float BLOW_SECONDS = 0.55f, SOLID = 0.92f, FADES_WITHIN = 0.6f, RING = 0.9f;
    constexpr Vec3 SHADE_INK{0.2f, 0.05f, 0.34f};
    if (hero.fx.shadeTime <= 0 || !hero.alive() || !showsMagic(hero) || length(hero.fx.shadePos - camera_.eye) > 70.0f) return;
    static Actor body;
    body = hero;
    body.id = FIRST_SHADE_ID - hero.id % IDS;
    body.fx = {}, body.breath = 0, body.ability = {}, body.decoy.owner = 0, body.dashTime = 0, body.hitStop = 0;
    body.anim.pos = hero.fx.shadePos, body.anim.yaw = hero.fx.shadeYaw;
    body.anim.velocity = {}, body.anim.airborne = false, body.anim.diving = false, body.anim.weaponDrawn = 1;
    body.anim.action = Action::None, body.anim.actionTime = 0;
    float next = 0;
    for (const ShadeEcho& echo : hero.fx.echoes)
        if (echo.left > 0 && (next <= 0 || echo.left < next)) next = echo.left;
    if (next > 0) body.anim.action = Action::Attack1, body.anim.attackStyle = hero.anim.attackStyle, body.anim.attackForm = hero.anim.attackForm, body.anim.attackStep = 0, body.anim.actionTime = std::max(0.0f, BLOW_SECONDS - next);
    const size_t first = dynamic_.size();
    addCharacter(body, lookOf(body));
    for (size_t i = first; i < dynamic_.size(); ++i) {
        DynamicInstance& piece = dynamic_[i];
        if (piece.shadowMesh.indexCount > 0) piece.mesh = piece.shadowMesh;
        piece.castsShadow = false;
        piece.flowing = false;
        piece.material = AFTERIMAGE_MATERIAL;
        piece.albedo = SHADE_INK;
        piece.emissive = SOLID * std::min(1.0f, hero.fx.shadeTime / FADES_WITHIN);
        piece.detailLayer = piece.surfaceLayer = -1;
        piece.pieceMask = 0;
        piece.standing = Standing::Neutral;
    }
    EffectShape pool;
    pool.kind = EffectKind::Orbit, pool.pos = hero.fx.shadePos + Vec3{0, 0.2f, 0}, pool.size = RING;
    pool.color = elementColours(Element::Shadow).tone, pool.accent = elementColours(Element::Shadow).light;
    pool.span = float(Element::Shadow) + CLOSED_RIBBON, pool.height = 0.2f, pool.age = 0.3f, pool.alpha = 0.85f, pool.yaw = float(window_.time()) * 1.6f;
    renderer_->effects.push_back(pool);
}

void Game::addThreads() {
    constexpr float SEEN = 70.0f, ANCHOR_HIGH = 1.25f, WIDTH = 0.09f, FADES_WITHIN = 1.0f;
    constexpr float HEIGHTS[] = {0.3f, 1.15f};
    const ElementColours frost = elementColours(Element::Frost);
    const float now = float(window_.time());
    std::vector<EffectShape>& out = renderer_->effects;
    const auto line = [&](Vec3 from, Vec3 to, float width, float alpha) {
        EffectShape& thread = appendBolt(out, from, to, width, 0.3f, alpha, 0.37f);
        thread.span = 0, thread.color = frost.tone, thread.accent = frost.light;
    };
    for (const Actor& a : shownSim().actors()) {
        if (a.fx.threadCount == 0 || !a.alive() || !showsMagic(a) || length(a.anim.pos - camera_.eye) > SEEN) continue;
        for (int k = 0; k < a.fx.threadCount; ++k) {
            const ThreadAnchor& anchor = a.fx.threads[size_t(k)];
            const float shown = std::min(1.0f, anchor.left / FADES_WITHIN), gleam = 0.85f + 0.15f * std::sin(now * 5.0f + float(k));
            line(anchor.at, anchor.at + Vec3{0, ANCHOR_HIGH, 0}, WIDTH, 0.8f * shown);
            if (!anchor.tied || k == 0) continue;
            for (const float height : HEIGHTS)
                line(a.fx.threads[size_t(k) - 1].at + Vec3{0, height, 0}, anchor.at + Vec3{0, height, 0}, WIDTH, gleam * shown);
        }
    }
}

/** The golem of the Luftschlag: it drops out of the sky, walks, raises both fists and brings them down. */
void Game::addGolem(const AbilityZone& zone) {
    constexpr int GOLEM_ID = -7100, IDS = 16;
    constexpr float FALL_SECONDS = 0.55f, FALL_METRES = 34.0f, SINKS = 0.7f, DEPTH = 3.4f;
    if (zone.kind != ZoneKind::Golem) return;
    const ZoneDef& def = zoneDef(abilityDef(zone.ability, zone.build), zone.part);
    if (zone.time < def.fuse - FALL_SECONDS) return;
    const int form = companionIndex(Companion::StormGolem);
    const EnemyDef& model = bodyDef(form);
    static Actor body;
    body.id = GOLEM_ID - zone.serial % IDS;
    body.faction = Faction::Player, body.hp = body.maxHp = 1;
    body.enemy.def = form;
    CharacterState& s = body.anim;
    s.species = Species::Automaton, s.scale = model.scale, s.seed = uint32_t(zone.serial), s.time = zone.time;
    s.pos = zone.pos, s.yaw = zone.yaw, s.velocity = zone.pace;
    const float speed = length(zone.pace), legs = model.scale * model.stride;
    s.walkPhase = std::fmod(zone.walked / (actorStepLength(std::max(speed, 1.0f), 0.0f) * 2.0f * legs), 1.0f);
    s.action = Action::None, s.actionTime = 0, s.airborne = false;
    if (const float left = def.fuse - zone.time; left > 0) s.pos.y += FALL_METRES * left / FALL_SECONDS, s.airborne = true, s.vertVel = -FALL_METRES / FALL_SECONDS;
    if (const float left = def.life - zone.time; left < SINKS) s.pos.y -= DEPTH * (1.0f - std::max(left, 0.0f) / SINKS);
    if (zone.swing >= 0) {
        const SkillAnimTiming& timing = skillAnimTiming(SkillAnim::BoilerSlam);
        s.action = Action::Skill, s.skillAnim = SkillAnim::BoilerSlam;
        s.actionTime = zone.swing < GOLEM_BLOW ? timing.release * zone.swing / GOLEM_BLOW : timing.release + (timing.length - timing.release) * (zone.swing - GOLEM_BLOW) / (GOLEM_SWING - GOLEM_BLOW);
    }
    addCharacter(body, lookOf(body));
}

void Game::addCurrents(float dt) {
    constexpr float SEEN = 70.0f;
    constexpr int MOST_CHAINED = 20;
    const WorldSim& shown = shownSim();
    std::vector<EffectShape>& out = renderer_->effects;
    const float now = float(window_.time());
    for (std::vector<LiveBolt>* live : {&bolts_, &meetings_}) {
        for (LiveBolt& b : *live) b.age += impactShow_.pictureTime(dt);
        std::erase_if(*live, [](const LiveBolt& b) { return b.age >= SKY_BOLT_SECONDS; });
    }
    for (LiveBolt& b : greatBlasts_) b.age += impactShow_.pictureTime(dt);
    std::erase_if(greatBlasts_, [](const LiveBolt& b) { return b.age >= GREAT_BLAST_SECONDS; });
    for (const LiveBolt& b : greatBlasts_) appendGreatBlast(out, b.at, b.size, b.age);
    for (const LiveBolt& b : bolts_) appendSkyBolt(out, b.at, b.size, b.age);
    for (const LiveBolt& b : meetings_) appendClash(out, b.at, b.age);
    const auto shows = [&](int id) {
        const Actor* by = shown.find(id);
        return by && showsMagic(*by);
    };
    for (const AbilityZone& z : shown.zones()) {
        if (z.kind != ZoneKind::Winch || !shows(z.owner) || length((z.pos + z.far) * 0.5f - camera_.eye) > SEEN) continue;
        const SkillDef& sk = abilityDef(z.ability, z.build);
        if (sk.surgeTime <= 0) continue;
        const WinchLine line = winchLine(shown, z);
        const float left = std::clamp(zoneDef(sk, z.part).life - z.time, 0.0f, 1.0f);
        appendRopeCurrent(out, line.pulley, line.middle, now);
        appendRopeCurrent(out, line.middle, line.hook, now + 0.31f);
        if (z.settled) appendCrackle(out, Vec3{line.hook.x, z.far.y, line.hook.z}, 0.6f, now + 0.53f, 0.9f * left);
    }
    for (const Actor& a : shown.actors()) {
        constexpr float MUZZLE = 1.35f, AHEAD = 1.5f, DRONE = 1.5f, SWELLS = 5.0f;
        const AbilityRun& run = a.ability;
        if (run.beaming <= 0 || run.beamReach <= AHEAD || !a.alive() || length(a.anim.pos - camera_.eye) > SEEN) continue;
        const Vec3 aim{run.aim.x, 0, run.aim.y}, chest = a.anim.pos + Vec3{0, MUZZLE * a.anim.scale, 0}, focus = chest + aim * AHEAD, end = chest + aim * run.beamReach;
        const float strength = std::min(1.0f, SWELLS * run.beaming) * (showsMagic(a) ? 1.0f : 0.6f);
        appendBeam(out, focus, end, strength, now);
        for (const AbilityZone& z : shown.zones())
            if (z.kind == ZoneKind::Wingman && z.owner == a.id) appendBolt(out, z.pos + Vec3{0, DRONE, 0}, focus, 0.4f * strength, 0.3f, 1.0f, std::fmod(now * 7.0f, 1.0f));
        for (const Vec3& at : {focus, end}) renderer_->dynamicLights.push_back({at, 7.0f, Vec3{4.0f, 2.9f, 1.2f} * strength, 0.0f});
        if (showsMagic(a) && fx_.range(0, 1) < 40.0 * dt)
            sparks_.push_back({end, Vec3{float(fx_.range(-3, 3)), float(fx_.range(0.5, 4)), float(fx_.range(-3, 3))}, 0.5f, 0, 0.06f, {1.0f, 0.75f, 0.35f}, true, 9.0f});
    }
    int chained = 0;
    for (const Actor& a : shown.actors()) {
        if (!a.alive() || length(a.anim.pos - camera_.eye) > SEEN) continue;
        if (a.fx.chainTime > 0 && chained < MOST_CHAINED && shows(a.fx.chainBy)) {
            ++chained;
            if (const Actor* tied = shown.find(a.fx.chainTo)) appendRopeCurrent(out, tied->anim.pos + Vec3{0, CHEST_HEIGHT * tied->anim.scale, 0}, a.anim.pos + Vec3{0, CHEST_HEIGHT * a.anim.scale, 0}, now);
            appendCrackle(out, a.anim.pos, a.anim.scale, now + 0.37f * float(a.id % 11), std::min(1.0f, 4.0f * a.fx.chainTime));
        }
        if (a.fx.sparkTime > 0 && a.fx.surgeTime <= 0) appendCrackle(out, a.anim.pos, a.anim.scale, now + 0.29f * float(a.id % 13), showsMagic(a) ? 0.6f : 0.3f);
        if (a.fx.fencePause > 0 && a.fx.stunTime > 0) appendCrackle(out, a.anim.pos, a.anim.scale, now + 0.41f * float(a.id % 7), 0.9f);
        if (a.fx.surgeTime > 0) {
            constexpr float FADES = 1.5f;
            const float left = std::min(1.0f, a.fx.surgeTime * FADES);
            appendCrackle(out, a.anim.pos, a.anim.scale, now + 0.29f * float(a.id % 13), (showsMagic(a) ? 0.8f : 0.35f) * left);
            if (showsMagic(a)) appendElementAura(out, Element::Storm, circledBody(a), now, 0.6f * left);
        }
        if (a.fx.tetherTime > 0 && shows(a.fx.tetherBy)) appendRopeCurrent(out, ropeSource(shown, *shown.find(a.fx.tetherBy), a), ropeKnot(a), now);
        if (a.fx.hurlTime > 0 && shows(a.fx.hurlBy) && fx_.range(0, 1) < 60.0 * dt)
            sparks_.push_back({a.anim.pos + Vec3{0, 0.2f, 0}, Vec3{float(fx_.range(-0.6, 0.6)), 0.7f, float(fx_.range(-0.6, 0.6))}, 0.6f, 0, 0.24f, {0.5f, 0.45f, 0.39f}, false, -0.4f});
    }
}

float Game::heroRush() const {
    const Actor& hero = shownSim().player();
    if (hero.ride.active()) return hero.ride.hung > 0 ? 0.0f : 1.0f;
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
    if (!cue || !drama_.strike(*cue)) return;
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
    if (const std::optional<EffectShape> stroke = brushStroke(path, inkOf(hero))) strokes_.push_back({*stroke, HEAD_START - strike});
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
    constexpr float ARM_STRETCH = 0.32f, BODY_STRETCH = 0.2f, HEIGHT_STRETCH = 0.09f, HANDS_TOGETHER = 0.75f;
    if (!drama_.stretchesPoses() || !dramatic(hero)) return;
    const HumanoidRig& rig = humanoidRig();
    const bool swings = animStrikeTime(hero.anim) >= 0;
    const AttackStep blow = swings ? basicAttack(hero.anim.attackStyle, hero.anim.attackForm).at(hero.anim.attackStep) : AttackStep{};
    const bool figure = blow.move != AttackMove::None && blow.move != AttackMove::Vent;
    const SwingStretch drawn = figure ? swingStretch(blow.move, actionTime, swingBeats(blow)) : SwingStretch{};
    if (std::abs(drawn.body) > 0.01f) {
        const Mat4 stretch = stretchAlong(hero.anim.pos, {0, 1, 0}, 1 + HEIGHT_STRETCH * drawn.body);
        for (Mat4& bone : world) bone = stretch * bone;
    }
    if (shootsWith(blow.move)) return;
    if (const float smear = figure ? drawn.limb : smearAt(actionTime, animStrikeTime(hero.anim)); smear > 0) {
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

void Game::swingHem(const Actor& a, ActorFx& fx) const {
    constexpr float STIFFNESS = 95.0f, DAMPING = 9.0f, TRAIL_SECONDS = 0.050f, LONGEST = 0.26f, LIFT = 0.35f, BREEZE = 0.022f, LONGEST_STEP = 0.033f;
    const float dt = std::min(frameDt_, LONGEST_STEP);
    const Vec2 trail = a.anim.velocity * -TRAIL_SECONDS;
    const float gust = BREEZE * env_.windStrength * (0.6f + 0.4f * std::sin(float(window_.time()) * 1.3f + float(a.id)));
    Vec3 wanted{trail.x + env_.windDir.x * gust, 0.0f, trail.y + env_.windDir.y * gust};
    const float reach = length(wanted);
    if (reach > LONGEST) wanted = wanted * (LONGEST / reach);
    wanted.y += LIFT * std::hypot(wanted.x, wanted.z);
    fx.hemVelocity = fx.hemVelocity + ((wanted - fx.hem) * STIFFNESS - fx.hemVelocity * DAMPING) * dt;
    fx.hem = fx.hem + fx.hemVelocity * dt;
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
    image.ink = inkOf(hero);
    image.bones.assign(renderer_->bones.begin() + boneBase, renderer_->bones.end());
    image.pieces.assign(dynamic_.begin() + std::ptrdiff_t(firstInstance), dynamic_.end());
    for (DynamicInstance& piece : image.pieces) {
        if (piece.shadowMesh.indexCount > 0) piece.mesh = piece.shadowMesh;
        piece.castsShadow = false;
        piece.flowing = false;
        piece.material = AFTERIMAGE_MATERIAL;
        piece.albedo = image.ink;
        piece.detailLayer = piece.surfaceLayer = -1;
        piece.pieceMask = 0;
        piece.standing = Standing::Neutral;
    }
}

/** The spirit armour: the figure's own body and blade once more, towering around it, so it moves and strikes along. */
void Game::addSpirit(const Actor& a, size_t firstInstance, int boneBase) {
    constexpr float RISING = 0.4f, FADING = 0.6f, OWN_TALL = 2.1f, LENT_TALL = 1.6f, FIRST_SHARE = 0.45f, BEHIND = 0.3f, BROKEN = 0.6f;
    const Actor* caller = a.fx.armorBy ? shownSim().find(a.fx.armorBy) : &a;
    if (a.fx.armorTime <= 0 || !a.alive() || a.decoy.active() || !caller || !showsMagic(*caller)) return;
    const float risen = std::clamp((a.fx.armorSpan - a.fx.armorTime) / RISING, 0.0f, 1.0f), left = std::clamp(a.fx.armorTime / FADING, 0.0f, 1.0f);
    const float TALL = caller->id == a.id ? OWN_TALL : LENT_TALL;
    const float grown = 1 - (1 - risen) * (1 - risen);
    const Vec3 back = Vec3{std::sin(a.anim.yaw), 0, std::cos(a.anim.yaw)} * -BEHIND;
    const Mat4 tower = Mat4::translate(a.anim.pos + back) * Mat4::scale(Vec3{1, 1, 1} * (TALL * (FIRST_SHARE + (1 - FIRST_SHARE) * grown))) * Mat4::translate(a.anim.pos * -1.0f);
    constexpr Vec3 BURNING_INK{1.0f, 0.46f, 0.14f}, STEAM_INK{0.82f, 0.92f, 0.99f};
    const Element el = a.fx.armorFrom != AbilityId::None ? abilityElement(abilityDef(a.fx.armorFrom, a.fx.armorBuild)) : elementOf(caller->cls);
    const Vec3 ink = el == Element::Fire ? BURNING_INK : el == Element::Steam ? STEAM_INK : inkOf(*caller);
    std::vector<Mat4>& bones = renderer_->bones;
    const size_t bodyEnd = bones.size(), pieceEnd = dynamic_.size();
    for (size_t i = size_t(boneBase); i < bodyEnd; ++i) {
        const Mat4 raised = tower * bones[i];
        bones.push_back(raised);
    }
    for (size_t i = firstInstance; i < pieceEnd; ++i) {
        DynamicInstance piece = dynamic_[i];
        if (piece.shadowMesh.indexCount > 0) piece.mesh = piece.shadowMesh;
        if (piece.boneBase >= 0) piece.boneBase = int(bodyEnd);
        else piece.model = tower * piece.model;
        piece.castsShadow = false;
        piece.flowing = false;
        piece.material = SPIRIT_MATERIAL;
        piece.albedo = ink;
        piece.emissive = grown * left * (a.fx.shield > 0 ? 1.0f : BROKEN);
        piece.detailLayer = piece.surfaceLayer = -1;
        piece.pieceMask = 0;
        piece.standing = Standing::Neutral;
        dynamic_.push_back(piece);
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
    renderer_->drama.stillness = plays ? stillness_ : 0.0f;
    advanceElementalLens(dt, plays);
    if (opts_.heldDrama == HeldDrama::None) return;
    ScreenDrama& held = renderer_->drama;
    held.focus = chest;
    held.blur = opts_.heldDrama == HeldDrama::Rush ? 1.0f : 0.0f;
    held.stillness = opts_.heldDrama == HeldDrama::Still ? 1.0f : 0.0f;
}

void Game::advanceElementalLens(float dt, bool plays) {
    constexpr float CALM_SHARE = 0.55f;
    const bool wanted = plays && drama_.level() != DramaLevel::Off;
    elementalLens_.advance(dt, wanted ? surgeOf(shownSim().player()) : std::nullopt);
    renderer_->elementalGlass = elementalLens_.glass();
    if (opts_.heldElement) renderer_->elementalGlass = {*opts_.heldElement, 1.0f, 0.37f};
    if (!renderer_->settings.lensEffects) renderer_->elementalGlass.share = 0;
    if (drama_.level() == DramaLevel::Calm) renderer_->elementalGlass.share *= CALM_SHARE;
}

void Game::chooseDrama(DramaLevel level) {
    drama_.choose(level);
    forgetDrama();
}

}  // namespace game
