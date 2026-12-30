#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/content/clear_view.hpp"
#include "game/content/companion_bodies.hpp"
#include "game/game.hpp"
#include "game/sim/skill_anim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr size_t PATROL_TRAIL = 18;
constexpr float EFFECT_METRES = 60.0f;
constexpr float PREVIEW_SPACING = 1.35f;
constexpr const char* EVERY_MOTION = "alle";
constexpr const char* MOTION_STRIPS = "streifen";
constexpr const char* DEATH_STRIPS = "todesstreifen";
constexpr size_t STRIP_HOLD_FRAMES = 5;
constexpr int STRIP_MOMENTS = 9;
constexpr float STRIP_SPACING = 2.0f, STRIP_YAW = 0.7f;
constexpr int PREVIEW_ID = -500;
constexpr float POOL_FADE_SECONDS = 1.2f;
constexpr float POOL_BUBBLES = 0.12f;
constexpr int VANISH_SPARKS = 5;
constexpr float CORE_HOVER_METRES = 0.8f;
const Vec3 TARGET_RING_COLOUR{2.4f, 0.16f, 0.08f}, OWN_RING_COLOUR{1.7f, 1.5f, 1.05f};
const Vec3 BOUNDARY_COLOUR{0.85f, 0.62f, 0.24f};

constexpr double CURSE_WISPS = 0.08;
const Vec3 CURSE_COLOUR{0.62f, 0.16f, 1.1f};

Vec3 poolColour(const EnemyPool& pool) {
    const EnemyTheme* theme = enemyCatalog().theme(pool.theme);
    return theme ? theme->colour : enemyCatalog().factions[size_t(pool.faction)].pools;
}

bool venting(SkillAnim anim) {
    return anim == SkillAnim::SteamVent || anim == SkillAnim::SteamCharge || anim == SkillAnim::PistonRoar || anim == SkillAnim::Overpressure ||
           anim == SkillAnim::BoilerSlam || anim == SkillAnim::SporePuff || anim == SkillAnim::LanternRain || anim == SkillAnim::RootGrasp || anim == SkillAnim::FurnaceBreath ||
           anim == SkillAnim::ForgeRain || anim == SkillAnim::StaffVerdict || anim == SkillAnim::WardRaise || anim == SkillAnim::PistonPunch || anim == SkillAnim::HourStrike;
}

struct PreviewMotion {
    Action action = Action::None;
    SkillAnim skill = SkillAnim::None;
    const EnemyClip* clip = nullptr;
    float speed = 0;
    float wings = 0;
};

bool previewMotion(const EnemyDef& def, const std::string& name, PreviewMotion& out) {
    if (name.empty() || name == "idle") return true;
    if (name == "walk") return out.speed = def.walk, true;
    if (name == "run") return out.speed = def.run, true;
    if (name == "hit") return out.action = Action::Hit, true;
    if (name == "death") return out.action = Action::Death, out.clip = def.motions && !def.motions->death.empty() ? &def.motions->death : nullptr, true;
    if (name == "fly") return out.speed = 0.6f * def.run, out.wings = 1, def.flight.active();
    out.action = Action::Skill;
    if (name == "alert") return out.skill = SkillAnim::EnemyAlert, out.clip = def.motions ? &def.motions->alarm : nullptr, true;
    if (name == "spawn") return out.skill = SkillAnim::EnemySpawn, true;
    for (const EnemyAbility& ability : def.abilities)
        if (ability.id == name) return out.skill = ability.anim, out.clip = ability.clip, out.wings = def.flight.active() && ability.stance == EnemyStance::Air ? 1.0f : 0.0f, true;
    if (parseEnemyAnim(name, out.skill)) return true;
    out.action = Action::None;
    return false;
}

std::vector<std::string> motionNames(const EnemyDef& def) {
    std::vector<std::string> names{"idle", "walk", "run", "alert", "spawn", "hit", "death"};
    if (def.flight.active()) names.push_back("fly");
    for (const EnemyAbility& ability : def.abilities) names.push_back(ability.id);
    return names;
}

float motionLength(const PreviewMotion& motion) {
    if (motion.action == Action::None) return 1.0f;
    if (motion.action == Action::Death && motion.clip) return motion.clip->seconds;
    return motion.action == Action::Skill ? skillAnimTiming(motion.skill).length : actionDuration(motion.action);
}

float telltaleMoment(const PreviewMotion& motion) {
    if (motion.action == Action::Skill) return skillAnimTiming(motion.skill).release * 0.9f;
    if (motion.action == Action::Death) return motionLength(motion) * 0.95f;
    return 0.15f;
}
}  // namespace

void Game::loadEnemies() {
    enemyView_.load(enemyCatalog(), companionBodies(), pbrBank_, *meshes_);
}

void Game::addEnemies() {
    if (opts_.studio || sim_->run().active) return;
    enemyView_.drawHideouts(*sim_, camera_, *renderer_);
    enemyView_.drawHazards(*sim_, camera_, *renderer_);
    enemyView_.drawBarriers(*sim_, camera_, sim_->player().anim.time, *renderer_);
    for (const EnemyTrap& trap : sim_->traps()) {
        GroundMarker m;
        m.center = trap.pos;
        m.radius = trap.radius;
        m.color = {1.6f, 0.75f, 0.12f};
        m.progress = trap.arming > 0 ? 0.2f : 1.0f;
        markDanger(m);
    }
    for (const EnemyPool& pool : sim_->pools()) {
        const float fade = std::min({1.0f, pool.left / POOL_FADE_SECONDS, (pool.total - pool.left) / (0.3f * POOL_FADE_SECONDS)});
        GroundMarker m;
        m.center = pool.pos;
        m.radius = pool.radius * (0.7f + 0.3f * fade);
        m.color = poolColour(pool) * std::max(fade, 0.0f);
        m.progress = 1.0f;
        markDanger(m);
        if (length(pool.pos - camera_.eye) > EFFECT_METRES || size_t(pool.faction) >= foeStage_.looks.size()) continue;
        const TitanLook& look = foeStage_.looks[size_t(pool.faction)];
        const MissileLook matter = pool.theme >= 0 ? MissileLook{Element::Nature, poolColour(pool), poolColour(pool)} : MissileLook{look.element, look.main, look.ember};
        const size_t first = renderer_->effects.size();
        appendPoolSurface(pool.pos, m.radius, std::max(fade, 0.0f), sim_->player().anim.time, matter, renderer_->effects);
        for (size_t i = first; i < renderer_->effects.size(); ++i) renderer_->effects[i].alpha *= effectShareBefore(renderer_->effects[i].pos, camera_.eye, sim_->player().anim.pos);
    }
}

void Game::addGroundMarks() {
    if (opts_.studio) return;
    groundMarks_.clear();
    appendFlightShades(*sim_, groundMarks_);
    for (const Actor& a : sim_->actors())
        if (a.alive() && !a.enemy.hidden() && a.enemy.lift <= 0 && enemyView_.hovers(a)) groundMarks_.push_back(hoverShade(a.anim.pos, a.anim.scale, CORE_HOVER_METRES * a.anim.scale));
    appendOwnRing(*sim_, groundMarks_);
    appendTargetRings(*sim_, focusedTarget(), groundMarks_);
    appendBossBoundaries(*sim_, groundMarks_);
    for (const GroundMark& mark : groundMarks_) {
        GroundMarker m;
        m.center = mark.at;
        m.radius = mark.radius;
        m.pattern = mark.kind == GroundMark::Shade ? GroundMarker::Shade : mark.kind == GroundMark::Own ? GroundMarker::OwnRing : GroundMarker::Outline;
        m.color = mark.kind == GroundMark::Own ? OWN_RING_COLOUR : mark.kind == GroundMark::Boundary ? BOUNDARY_COLOUR : TARGET_RING_COLOUR;
        m.progress = mark.strength;
        renderer_->markers.push_back(m);
    }
}

void Game::curseEffects() {
    for (const Actor& a : sim_->actors()) {
        const int marks = a.fx.curse.marks;
        if (marks == 0 || length(a.anim.pos - camera_.eye) > EFFECT_METRES || fx_.range(0, 1) > CURSE_WISPS * double(marks)) continue;
        const float angle = float(fx_.range(0, 2 * PI));
        const Vec3 at = a.anim.pos + Vec3{std::sin(angle) * 0.42f, float(fx_.range(0.2, 1.5)), std::cos(angle) * 0.42f};
        sparks_.push_back({at, {std::cos(angle) * 0.5f, 0.7f, -std::sin(angle) * 0.5f}, 0.8f, 0, 0.055f, CURSE_COLOUR, true, -0.4f});
    }
}

void Game::updateEnemyEffects() {
    curseEffects();
    for (const Projectile& p : sim_->projectiles()) {
        if (p.missile < 0) continue;
        const EnemyPropDef& look = enemyCatalog().props[size_t(p.missile)];
        if (look.light > 0) sparks_.push_back({p.pos, {0, 0.3f, 0}, 0.3f, 0, 0.07f, look.colour, true, -0.2f});
    }
    for (const EnemyPool& pool : sim_->pools()) {
        if (fx_.range(0, 1) > double(POOL_BUBBLES * pool.radius) || length(pool.pos - camera_.eye) > EFFECT_METRES) continue;
        const float angle = float(fx_.range(0, 2 * PI)), reach = pool.radius * std::sqrt(float(fx_.range(0, 1)));
        const Vec3 at = pool.pos + Vec3{std::sin(angle) * reach, 0.05f, std::cos(angle) * reach};
        const EnemyTheme* theme = enemyCatalog().theme(pool.theme);
        const float rise = theme ? theme->motes.rise : float(fx_.range(0.3, 0.9));
        sparks_.push_back({at, {0, rise, 0}, float(fx_.range(0.6, 1.2)), 0, theme ? theme->motes.size : 0.05f, poolColour(pool), !theme || theme->motes.glow, -0.3f});
    }
    for (const Actor& a : sim_->actors()) {
        const EnemyDef* def = sim_->enemyDef(a);
        if (!def || !a.alive() || a.enemy.hidden() || length(a.anim.pos - camera_.eye) > EFFECT_METRES) continue;
        const EnemyFaction& faction = enemyCatalog().factions[size_t(def->faction)];
        const Vec3 fumes = faction.fumes, embers = faction.sparks;
        const float scale = a.anim.scale;
        if (const EnemyTheme* theme = enemyCatalog().theme(a.enemy.theme); theme && fx_.range(0, 1) < double(theme->motes.rate)) {
            const float angle = float(fx_.range(0, 2 * PI));
            const Vec3 at = a.anim.pos + Vec3{std::sin(angle) * 0.4f, float(fx_.range(0.3, 1.6)), std::cos(angle) * 0.4f} * scale;
            sparks_.push_back({at, {0, theme->motes.rise, 0}, 0.9f, 0, theme->motes.size, theme->colour, theme->motes.glow, -0.2f});
        }
        const Vec3 ahead{std::sin(a.anim.yaw), 0, std::cos(a.anim.yaw)};
        const Vec3 boiler = a.anim.pos + Vec3{0, 1.25f * scale, 0} - ahead * (0.25f * scale);
        if (a.anim.action == Action::Skill && a.anim.skillAnim == SkillAnim::EnemySpawn && a.anim.actionTime < 0.7f) {
            const float angle = float(fx_.range(0, 2 * PI));
            sparks_.push_back({a.anim.pos + Vec3{0, 0.2f, 0}, Vec3{std::cos(angle), float(fx_.range(0.5, 1.6)), std::sin(angle)} * 1.8f, 0.6f, 0, 0.16f, {0.36f, 0.30f, 0.24f}, false, 3.0f});
            continue;
        }
        if (a.enemy.lift > 0 && fx_.range(0, 1) < 0.7) {
            const Vec3 nozzle = a.anim.pos + Vec3{float(fx_.range(-0.07, 0.07)), 1.05f * scale, 0} - ahead * (0.30f * scale);
            sparks_.push_back({nozzle, Vec3{float(fx_.range(-0.4, 0.4)), -2.4f, float(fx_.range(-0.4, 0.4))} - ahead * 0.8f, 0.55f, 0, 0.13f, fumes, false, -0.6f});
        }
        if (bodyPresence(a.anim) < 1.0f)
            for (int k = 0; k < VANISH_SPARKS; ++k) {
                const float angle = float(fx_.range(0, 2 * PI));
                const Vec3 at = a.anim.pos + Vec3{std::sin(angle) * 0.25f, float(fx_.range(0.1, 1.8)) * scale, std::cos(angle) * 0.25f};
                sparks_.push_back({at, Vec3{std::sin(angle) * 1.8f, float(fx_.range(-0.4, 1.2)), std::cos(angle) * 1.8f}, 0.55f, 0, 0.06f, embers, true, -0.5f});
            }
        if (a.enemy.crashed > 0 && fx_.range(0, 1) < 0.35)
            sparks_.push_back({boiler, Vec3{float(fx_.range(-1.4, 1.4)), float(fx_.range(0.8, 2.2)), float(fx_.range(-1.4, 1.4))}, 0.45f, 0, 0.05f, embers, true, 4.0f});
        const bool stoker = def->towering();
        if (stoker && fx_.range(0, 1) < 0.10) sparks_.push_back({boiler + Vec3{0, 0.45f * scale, 0}, {0, 0.9f, 0}, 1.1f, 0, 0.14f * scale, fumes, false, -0.4f});
        if (a.enemy.overheated > 0 && fx_.range(0, 1) < 0.6) {
            const float angle = float(fx_.range(0, 2 * PI));
            const Vec3 out{std::sin(angle), float(fx_.range(0.4, 1.4)), std::cos(angle)};
            sparks_.push_back({boiler, out * 1.6f, float(fx_.range(0.6, 1.1)), 0, 0.22f * scale, fumes, false, -0.8f});
            sparks_.push_back({boiler, out * 2.4f, 0.5f, 0, 0.05f, embers, true, 4.0f});
        }
        if (a.anim.action != Action::Skill || !venting(a.anim.skillAnim)) continue;
        const float since = a.anim.actionTime - skillAnimTiming(a.anim.skillAnim).release;
        if (since < 0) {
            if (fx_.range(0, 1) < 0.35)
                sparks_.push_back({boiler, Vec3{float(fx_.range(-1.2, 1.2)), float(fx_.range(0.6, 2.0)), float(fx_.range(-1.2, 1.2))}, 0.35f, 0, 0.05f, embers, true, 3.0f});
            continue;
        }
        if (since > 0.7f) continue;
        const bool breath = a.anim.skillAnim == SkillAnim::FurnaceBreath;
        const bool ring = a.anim.skillAnim != SkillAnim::SteamVent && !breath;
        for (int k = 0; k < 4; ++k) {
            const float angle = ring ? float(fx_.range(0, 2 * PI)) : a.anim.yaw + float(fx_.range(-0.6, 0.6));
            const Vec3 out{std::sin(angle), float(fx_.range(0.05, 0.4)), std::cos(angle)};
            sparks_.push_back({a.anim.pos + Vec3{0, 0.9f * scale, 0} + out * 0.5f, out * float(fx_.range(3.5, 7.0)), float(fx_.range(0.4, 0.8)), 0, 0.26f * scale, fumes, false, -0.5f});
            if (breath) sparks_.push_back({a.anim.pos + Vec3{0, 0.8f * scale, 0} + out * 0.6f, out * float(fx_.range(5.0, 9.0)), float(fx_.range(0.35, 0.7)), 0, 0.12f * scale, embers, true, -0.6f});
        }
    }
}

bool Game::previewEnemies(const std::string& which, const std::string& motion, float seconds) {
    enemyPreview_.clear();
    enemyStrips_ = motion == MOTION_STRIPS || motion == DEATH_STRIPS;
    const bool every = motion == MOTION_STRIPS || motion == EVERY_MOTION;
    const EnemyCatalog& catalog = enemyCatalog();
    for (size_t i = 0; i < catalog.enemies.size() + companionBodies().size(); ++i) {
        const EnemyDef& def = bodyDef(int(i));
        const bool foe = i < catalog.enemies.size();
        if (which != def.id && !(foe && (which == "all" || which == catalog.factions[size_t(def.faction)].id))) continue;
        const std::vector<std::string> motions = every ? motionNames(def) : std::vector<std::string>{motion == DEATH_STRIPS ? "death" : motion};
        for (const std::string& name : motions) {
            PreviewMotion probe;
            if (!previewMotion(def, name, probe)) return false;
            enemyPreview_.push_back({int(i), name, motion == EVERY_MOTION ? telltaleMoment(probe) : seconds});
        }
    }
    if (enemyPreview_.empty()) return false;
    if (enemyStrips_) enemyFilm_ = enemyPreview_;
    showcase_ = SHOWCASE_ENEMIES;
    return true;
}

void Game::cutEnemyStrip() {
    const EnemyPreview& shown = enemyFilm_[(enemyFrame_ / STRIP_HOLD_FRAMES) % enemyFilm_.size()];
    const EnemyDef& def = bodyDef(shown.def);
    if (enemyFrame_++ % STRIP_HOLD_FRAMES == 0) std::printf("Streifen: %s %s\n", def.id.c_str(), shown.motion.c_str());
    PreviewMotion motion;
    previewMotion(def, shown.motion, motion);
    const bool resting = motion.action == Action::None && motion.speed == 0 && def.motions;
    const float length = resting ? def.motions->idle.seconds : motionLength(motion);
    enemyPreview_.clear();
    for (int k = 0; k < STRIP_MOMENTS; ++k) enemyPreview_.push_back({shown.def, shown.motion, length * (float(k) + (motion.action == Action::Death ? 1.0f : 0.5f)) / float(STRIP_MOMENTS)});
}

void Game::addEnemyPreview() {
    if (enemyStrips_) cutEnemyStrip();
    const Actor& p = sim_->player();
    const float middle = 0.5f * float(enemyPreview_.size() - 1);
    enemyPreviewClock_ += frameDt_;
    float spacing = 0;
    for (const EnemyPreview& preview : enemyPreview_) spacing = std::max(spacing, PREVIEW_SPACING * bodyDef(preview.def).scale);
    for (size_t k = 0; k < enemyPreview_.size(); ++k) {
        const EnemyPreview& preview = enemyPreview_[k];
        const EnemyDef& def = bodyDef(preview.def);
        PreviewMotion motion;
        previewMotion(def, preview.motion, motion);
        const float seconds = preview.seconds >= 0 ? preview.seconds : std::fmod(enemyPreviewClock_, motionLength(motion));
        Actor a;
        a.id = PREVIEW_ID - int(k);
        a.faction = Faction::Hostile;
        a.hp = a.maxHp = def.health;
        a.enemy.def = preview.def;
        a.anim.scale = enemyStrips_ ? 1.0f : def.scale;
        a.anim.species = def.species;
        a.anim.seed = enemyStrips_ ? 0u : uint32_t(k + 1) * 2654435761u;
        a.anim.pos = p.anim.pos + Vec3{(float(k) - middle) * (enemyStrips_ ? STRIP_SPACING : spacing), 0, 0};
        if (enemyStrips_) a.anim.yaw = STRIP_YAW;
        a.anim.action = motion.action;
        a.anim.skillAnim = motion.skill;
        a.anim.clip = motion.clip;
        a.anim.actionTime = a.anim.time = seconds;
        a.anim.velocity = {0, motion.speed};
        a.anim.wings = motion.wings;
        a.anim.airborne = a.anim.boosting = motion.wings > 0 && motion.action == Action::None;
        if (a.anim.airborne) a.anim.pos.y += 0.35f * def.scale;
        a.anim.walkPhase = motion.speed > 0 ? seconds - std::floor(seconds) : 0.0f;
        addCharacter(a, lookOf(a));
    }
}

void Game::simulateAhead(float seconds, float step) {
    if (seconds <= 0) return;
    for (float ahead = 0; ahead < seconds; ahead += step) update(step);
    sparks_.clear();
    texts_.clear();
    flashLights_.clear();
}

bool Game::visitPatrol() {
    const Vec3 hero = sim_->player().anim.pos;
    const EnemyGroup* nearest = nullptr;
    for (const EnemyGroup& g : sim_->enemyGroups()) {
        if (!g.marching || g.trail.size() < PATROL_TRAIL) continue;
        if (!nearest || length(g.at - Vec2{hero.x, hero.z}) < length(nearest->at - Vec2{hero.x, hero.z})) nearest = &g;
    }
    if (!nearest) return false;
    const Vec3 behind = nearest->trail.front();
    const Vec2 toward = nearest->at - Vec2{behind.x, behind.z};
    std::printf("Streife: %s\n", enemyCatalog().groups[size_t(nearest->def)].name.c_str());
    teleport(behind.x, behind.z);
    sim_->player().anim.pos = camFocus_ = behind;
    camYaw_ = std::atan2(-toward.x, -toward.y);
    return true;
}

bool Game::rehearseFoe(const std::string& id) {
    constexpr float AHEAD = 5.0f;
    foeRehearsal_ = {};
    foeRehearsal_.def = enemyCatalog().enemyIndex(id);
    if (foeRehearsal_.def < 0 || !enterArena(arenaTitan(), 1)) return false;
    const CharacterState& hero = sim_->player().anim;
    foeRehearsal_.hero = hero.pos;
    foeRehearsal_.stand = hero.pos + Vec3{std::sin(hero.yaw), 0, std::cos(hero.yaw)} * AHEAD;
    sim_->keepHeroUnharmed(true);
    sim_->spawnEnemy(foeRehearsal_.def, {foeRehearsal_.stand.x, foeRehearsal_.stand.z});
    foeRehearsal_.foe = sim_->actors().back().id;
    sim_->find(foeRehearsal_.foe)->enemy.presented = true;
    foeRehearsal_.clock = FOE_REHEARSAL_SECONDS;
    return true;
}

void Game::continueFoeRehearsal(float dt) {
    Actor* foe = foeRehearsal_.def >= 0 ? sim_->find(foeRehearsal_.foe) : nullptr;
    if (!foe) return;
    foeRehearsal_.clock -= dt;
    if (foe->enemy.ability < 0 && foe->enemy.forced < 0) foe->attackCooldown = FOE_REHEARSAL_SECONDS;
    if (foeRehearsal_.clock > 0) return;
    foeRehearsal_.clock = FOE_REHEARSAL_SECONDS;
    const EnemyDef& def = enemyCatalog().enemies[size_t(foeRehearsal_.def)];
    const int ability = foeRehearsal_.next++ % int(def.abilities.size());
    foe->hp = foe->maxHp, foe->anim.pos = foeRehearsal_.stand;
    foe->attackCooldown = 0, foe->enemy.presented = true;
    sim_->player().anim.pos = foeRehearsal_.hero;
    sim_->commandEnemy(foe->id, ability);
    std::printf("Angriff: %s %s\n", def.id.c_str(), def.abilities[size_t(ability)].id.c_str());
}

bool Game::startEnemyFight(const std::string& id) {
    const int def = enemyCatalog().enemyIndex(id);
    if (def < 0) return false;
    const Actor& p = sim_->player();
    const Vec2 at = sim_->findSpawn(p.anim.pos.x + std::sin(p.anim.yaw) * 7.0f, p.anim.pos.z + std::cos(p.anim.yaw) * 7.0f);
    sim_->spawnEnemy(def, at);
    return true;
}

}  // namespace game
