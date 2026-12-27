#include "game/content/companion_bodies.hpp"

#include <array>

namespace game {

namespace {
EnemyDef stormGolem() {
    EnemyDef d;
    d.id = "storm_golem", d.name = "Donnergolem", d.model = "models/allies/golem/storm_golem.glb";
    d.rank = EnemyRank::Elite, d.species = Species::Automaton;
    d.scale = 1.72f, d.stride = 0.82f;
    d.posture.spine = 0.04f, d.posture.arms = 0.12f, d.posture.spread = 0.18f, d.posture.elbows = 0.40f;
    d.light.colour = {0.24f, 0.62f, 1.0f}, d.light.strength = 2.8f, d.light.bone = "chest";
    d.abilities.emplace_back();
    d.abilities.back().id = "doppelfaust", d.abilities.back().anim = SkillAnim::BoilerSlam;
    return d;
}
}  // namespace

std::span<const EnemyDef> companionBodies() {
    static const std::array<EnemyDef, size_t(Companion::Count)> bodies{stormGolem()};
    return bodies;
}

int companionIndex(Companion companion) { return int(enemyCatalog().enemies.size()) + int(companion); }

const EnemyDef& bodyDef(int def) {
    const std::vector<EnemyDef>& enemies = enemyCatalog().enemies;
    return size_t(def) < enemies.size() ? enemies[size_t(def)] : companionBodies()[size_t(def) - enemies.size()];
}

}  // namespace game
