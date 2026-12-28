#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/body_material.hpp"
#include "game/content/appearance.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/enemy_anim.hpp"
#include "game/sim/enemy_motion.hpp"

namespace game {

enum class EnemyRank : uint8_t { Common, Specialist, Elite, Boss };
enum class EnemyArchetype : uint8_t { Melee, Ranged, Magic };
enum class PatrolKind : uint8_t { Guard, Wander, Route };
enum class EnemyAbilityKind : uint8_t { Strike, Area, Barrage, Throw, Lob, Trap, Leap, Charge, Summon, Rally, Mend, Vault, Airdrop, Blink, Rewind };
enum class EnemyStance : uint8_t { Any, Ground, Air };
enum class EnemyAreaShape : uint8_t { Circle, Ring, Cone };
enum class ItemKind : uint8_t { Material, Quest, Gear };

struct ValueRange {
    float min = 0, max = 0;
};

struct EnemyPoolSpec {
    float seconds = 0;
    float radius = 0;
    float damage = 0;
    float slow = 0;
    float mend = 0;
    float stall = 0;
    float haste = 0;
};

constexpr int MAX_CURSE_MARKS = 5;

struct EnemyCurse {
    int marks = 0;
    float seconds = 9;
    float drain = 0;
    float weaken = 0;
    float burst = 0;
};

struct EnemyAbility {
    std::string id, name;
    EnemyAbilityKind kind = EnemyAbilityKind::Strike;
    EnemyAreaShape shape = EnemyAreaShape::Circle;
    int missile = -1;
    SkillAnim anim = SkillAnim::None;
    const EnemyClip* clip = nullptr;
    float windup = 0.5f;
    float travel = 0;
    float cooldown = 3;
    ValueRange range{0, 2};
    float radius = 2, inner = 0, halfAngle = 1;
    float damage = 1;
    float speed = 18;
    float distance = 0;
    float duration = 0;
    float slow = 0, slowTime = 0;
    float knockback = 0;
    float guard = 0, shield = 0;
    float spread = 0;
    float mend = 0;
    float heat = 0;
    float ward = 0;
    float sky = 0;
    EnemyStance stance = EnemyStance::Any;
    EnemyPoolSpec pool;
    EnemyCurse curse;
    int count = 1;
    int echoes = 0;
    float echoGap = 0.9f;
    int minPhase = 0;
    int summon = -1;
    int then = -1;
    bool signature = false;
    bool opener = false;
    bool whileFleeing = false;
};

struct EnemyPhase {
    float below = 0;
    float speed = 1, damage = 1, haste = 1;
    std::string banner;
    int cast = -1;
};

struct EnemyPosture {
    float spine = 0, neck = 0, crouch = 0;
    float arms = 0, spread = 0, elbows = 0;
    float carryLeft = 0;
    float hover = 0;
};

struct EnemyLight {
    mm::Vec3 colour{1, 1, 1};
    float strength = 0;
    std::string bone = "chest";
};

struct EnemyPatrol {
    PatrolKind kind = PatrolKind::Wander;
    float radius = 6;
    ValueRange pause{2, 5};
    std::vector<mm::Vec2> route;
};

struct EnemyRegeneration {
    float rate = 0;
    float delay = 4;
};

struct EnemyHeat {
    float gain = 0;
    float cool = 0.08f;
    float seconds = 4;
    float exposed = 1.5f;
    int cast = -1;
    EnemyPoolSpec pool;

    bool active() const { return gain > 0; }
};

struct EnemyArmour {
    float front = 0, back = 0;
    float halfAngle = 1.2f;
};

struct EnemyBarrier {
    float strength = 0;
    float delay = 6;
    float recharge = 2;
    float stagger = 2.5f;
    float exposed = 1.4f;

    bool active() const { return strength > 0; }
};

struct EnemyFlight {
    float seconds = 0;
    float rest = 8;
    float height = 2.2f;
    float breakAt = 0.12f;
    float stagger = 3;
    float exposed = 1.4f;

    bool active() const { return seconds > 0; }
};

constexpr int MAX_ENEMY_ABILITIES = 8;

struct EnemyDef {
    std::string id, name, model;
    int faction = 0;
    EnemyRank rank = EnemyRank::Common;
    EnemyArchetype archetype = EnemyArchetype::Melee;
    Species species = Species::Human;
    BodyMaterial body = BodyMaterial::Flesh;
    float scale = 1;
    float health = 50, damage = 8, defense = 0, poise = 0;
    float walk = 1.6f, run = 4.2f;
    float aggro = 16, leash = 50, ambush = 6, assist = 14;
    ValueRange preferred{1.2f, 2.0f};
    float partyHealth = 0;
    float stride = 1;
    EnemyRegeneration regeneration;
    EnemyHeat heat;
    EnemyArmour armour;
    EnemyBarrier barrier;
    EnemyFlight flight;
    int xp = 10;
    int loot = -1;
    EnemyPatrol patrol;
    EnemyPosture posture;
    EnemyLight light;
    std::vector<EnemyAbility> abilities;
    std::vector<EnemyPhase> phases;
    std::shared_ptr<const EnemyMotions> motions;

    const EnemyAbility& attack() const { return abilities.front(); }
    bool rewinds() const;
    bool towering() const { return rank == EnemyRank::Elite || rank == EnemyRank::Boss; }
};

struct FactionPresence {
    std::string map;
    int groups = 0;
};

struct EnemyFaction {
    std::string id, name, motto;
    mm::Vec3 colour{1, 1, 1};
    mm::Vec3 fumes{0.82f, 0.84f, 0.86f};
    mm::Vec3 sparks{1.0f, 0.5f, 0.16f};
    mm::Vec3 pools{0.2f, 1.1f, 0.7f};
    int hideout = -1;
    int wardShard = -1;
    std::vector<FactionPresence> presence;

    int groupsOn(const std::string& map) const;
};

struct EnemyPropDef {
    std::string id, model;
    float spin = 4;
    float light = 0;
    mm::Vec3 colour{1, 1, 1};
};

struct ItemDef {
    std::string id, name;
    ItemKind kind = ItemKind::Material;
    float power = 0;
};

struct LootDrop {
    int item = -1;
    float chance = 1;
    int min = 1, max = 1;
};

struct LootTable {
    std::string id;
    int coinsMin = 0, coinsMax = 0;
    std::vector<LootDrop> drops;
};

constexpr int MAX_GROUP_MEMBERS = 8;

struct GroupMember {
    int enemy = -1;
    int min = 1, max = 1;
};

struct GroupPresence {
    std::string map;
    float weight = 1;
};

struct RoamingGroup {
    std::string id, name;
    int faction = 0;
    std::vector<GroupPresence> presence;
    std::vector<GroupMember> members;
    ValueRange distance{70, 5000};
    float ambush = 0;
    int limit = 4;
    float respawn = 30;

    float weightOn(const std::string& map) const;
    bool has(int enemy) const;
};

struct QuestDef {
    std::string id, name, text, map;
    int killEnemy = -1, collectItem = -1;
    int count = 1;
    int after = -1;
    int xp = 0, coins = 0;
    float power = 0;
};

struct ThemeMotes {
    float rise = 0.6f, size = 0.06f, rate = 0.25f;
    bool glow = false;
};

struct EnemyTheme {
    std::string id, name;
    mm::Vec3 colour{1, 1, 1};
    ThemeMotes motes;
    std::vector<int> variantOf;
};

struct EnemyCatalog {
    std::vector<EnemyFaction> factions;
    std::vector<EnemyPropDef> props;
    std::vector<ItemDef> items;
    std::vector<LootTable> loot;
    std::vector<EnemyDef> enemies;
    std::vector<RoamingGroup> groups;
    std::vector<QuestDef> quests;
    std::vector<EnemyTheme> themes;
    std::vector<EnemyDef> variants;

    int enemyIndex(const std::string& id) const;
    int propIndex(const std::string& id) const;
    int itemIndex(const std::string& id) const;
    int lootIndex(const std::string& id) const;
    int groupIndex(const std::string& id) const;
    int questIndex(const std::string& id) const;
    int themeIndex(const std::string& id) const;
    const EnemyDef* enemy(int index) const { return index >= 0 && index < int(enemies.size()) ? &enemies[size_t(index)] : nullptr; }
    const EnemyTheme* theme(int index) const { return index >= 0 && index < int(themes.size()) ? &themes[size_t(index)] : nullptr; }
    bool overlaid(int enemy, int themeId) const;
    const EnemyDef* enemy(int index, int themeId) const { return overlaid(index, themeId) ? &variants[size_t(themes[size_t(themeId)].variantOf[size_t(index)])] : enemy(index); }
};

constexpr float THEME_STRENGTH_TOLERANCE = 0.1f;

float abilityUseValue(const EnemyAbility& ability);

bool addEnemyDefinitions(const std::string& json, EnemyCatalog& catalog, std::vector<std::string>& problems);
bool addEnemyThemes(const std::string& json, EnemyCatalog& catalog, std::vector<std::string>& problems);
EnemyCatalog loadEnemyCatalog(const std::string& directory, std::vector<std::string>& problems);
void attachEnemyMotions(const std::string& directory, EnemyCatalog& catalog, std::vector<std::string>& problems);
const EnemyCatalog& enemyCatalog();

bool parseEnemyAnim(const std::string& name, SkillAnim& out);
const char* rankName(EnemyRank rank);
float defenseReduction(float defense);

}  // namespace game
