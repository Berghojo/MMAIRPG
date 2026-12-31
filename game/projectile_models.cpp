#include "game/projectile_models.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/current_effects.hpp"
#include "game/content/model_asset.hpp"

namespace game {

namespace {

constexpr float NEAR_LOD_METRES = 22.0f, MID_LOD_METRES = 60.0f, DRAW_METRES = 140.0f;
constexpr float DRONE_HEIGHT = 1.7f, DRONE_RISE_SECONDS = 0.7f, DRONE_BOB = 0.06f, UNFOLD_SECONDS = 0.25f;
constexpr float CREASE_DEGREES = 40.0f;

float eased(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

void ProjectileModels::load(mm::MeshPool& pool) {
    for (int p = 1; p < int(ProjectileProp::Count); ++p) {
        const ProjectileProp prop = ProjectileProp(p);
        palettes_[size_t(p)] = propPalette(prop);
        const std::string assetPath = propAssetPath(prop);
        const auto& asset = cachedModelAsset(assetPath);
        if (!asset) continue;
        for (int lod = 0; lod < LODS && lod < asset->lodCount; ++lod) {
            std::array<mm::hs::Soup, SLOT_COUNT> soups;
            for (const ModelAssetPart& part : asset->parts) {
                if (part.slot < 0 || part.slot >= SLOT_COUNT) continue;
                const mm::hs::Soup& from = part.lods[size_t(lod)];
                mm::hs::Soup& into = soups[size_t(part.slot)];
                const uint32_t base = uint32_t(into.p.size());
                into.p.insert(into.p.end(), from.p.begin(), from.p.end());
                for (uint32_t i : from.idx) into.idx.push_back(base + i);
            }
            for (int s = 0; s < SLOT_COUNT; ++s) {
                if (soups[size_t(s)].idx.empty()) continue;
                meshes_[size_t(p)][size_t(lod)][size_t(s)] = pool.add(mm::hs::toMesh(soups[size_t(s)], CREASE_DEGREES));
                triangles_[size_t(p)][size_t(lod)] += soups[size_t(s)].triangles();
            }
        }
    }
}

void ProjectileModels::draw(ProjectileProp prop, const mm::Mat4& model, float distance, std::vector<mm::DynamicInstance>& out) const {
    const int lod = distance < NEAR_LOD_METRES ? 0 : distance < MID_LOD_METRES ? 1 : 2;
    for (int s = 0; s < SLOT_COUNT; ++s) {
        const mm::MeshHandle& mesh = meshes_[size_t(prop)][size_t(lod)][size_t(s)];
        if (mesh.indexCount == 0) continue;
        const SlotMaterial& m = palettes_[size_t(prop)][size_t(s)];
        mm::DynamicInstance d;
        d.mesh = mesh;
        d.castsShadow = false;
        d.model = model;
        d.albedo = m.albedo;
        d.roughness = m.rough;
        d.metallic = m.metal;
        d.emissive = m.emissive;
        d.material = m.type;
        out.push_back(d);
    }
}

constexpr float SLUGS_PER_METRE = 3.0f;
constexpr float HAULER_HEIGHT = 2.6f, ANCHOR_SIZE = 1.15f, ANCHOR_ABOVE = 0.25f, HANGS_AT = 2.3f;

void ProjectileModels::append(const WorldSim& sim, const mm::Vec3& camera, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    for (const Projectile& pr : sim.projectiles()) {
        if (pr.blade() || pr.petal) continue;
        const float distance = length(pr.pos - camera);
        if (pr.drone && distance <= DRAW_METRES) {
            constexpr float SIZE = 0.42f, BUZZ = 34.0f, NOSE = 0.22f;
            const Vec3 bob{0, 0.05f * std::sin(pr.hunts * BUZZ), 0};
            draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, SIZE}, pr.pos + bob, std::atan2(pr.dir.x, pr.dir.y), -NOSE, 0), distance, out);
            continue;
        }
        const PropSpec spec = shotProp(pr.skill);
        if (spec.prop == ProjectileProp::None || distance > DRAW_METRES) continue;
        const float yaw = std::atan2(pr.dir.x, pr.dir.y);
        draw(spec.prop, propTransform(spec, pr.pos, yaw, std::atan(pr.climb), -spec.spin * pr.left), distance, out);
    }
    for (const AbilityZone& z : sim.zones())
        if (const float distance = length((z.pos + z.far) * 0.5f - camera); z.kind == ZoneKind::Winch && distance <= DRAW_METRES) appendWinch(sim, z, distance, out);
    for (const Actor& a : sim.actors()) {
        const float distance = length(a.anim.pos - camera);
        if (distance <= DRAW_METRES) appendRope(sim, a, distance, out), appendFetters(sim, a, distance, out);
        if (a.ride.lone && distance <= DRAW_METRES) {
            const Vec3 drone = a.ride.far + Vec3{0, HANGS_AT + ANCHOR_ABOVE + 0.06f * std::sin(4.0f * a.ride.hung), 0};
            draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, ANCHOR_SIZE}, drone, std::atan2(a.ride.far.x - a.ride.winch.x, a.ride.far.z - a.ride.winch.z), 0, 0), distance, out);
            rope(ropeHand(a), drone, 0, distance, out);
        }
        if (a.fx.frozenTime <= 0 || !a.alive() || distance > DRAW_METRES) continue;
        const float size = 0.75f * a.anim.scale, tall = 2.6f * a.anim.scale;
        draw(ProjectileProp::IceFloor, Mat4::translate(a.anim.pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, float(a.id % 11))) * Mat4::scale({size, tall, size}), distance, out);
    }
}


mm::Vec3 ropeHand(const Actor& a) {
    constexpr float HAND_HEIGHT = 1.5f, HAND_AHEAD = 0.45f;
    const float yaw = a.ability.active() ? std::atan2(a.ability.direction.x, a.ability.direction.y) : a.anim.yaw;
    return a.anim.pos + mm::Vec3{std::sin(yaw) * HAND_AHEAD, HAND_HEIGHT * a.anim.scale, std::cos(yaw) * HAND_AHEAD};
}

mm::Vec3 ropeSource(const WorldSim& sim, const Actor& by, const Actor& a) {
    constexpr float FARTHEST = 16.0f;
    if (by.ability.hooked == a.id) return ropeHand(by);
    mm::Vec3 from = ropeHand(by);
    float nearest = FARTHEST;
    for (const AbilityZone& z : sim.zones()) {
        const float way = mm::length(z.pos - a.anim.pos);
        if (z.kind == ZoneKind::Hauler && z.owner == by.id && z.primed > 0 && way < nearest) nearest = way, from = z.pos + mm::Vec3{0, HAULER_HEIGHT, 0};
    }
    return from;
}

mm::Vec3 ropeKnot(const Actor& a) { return a.anim.pos + mm::Vec3{0, 1.1f * a.anim.scale, 0}; }

void ProjectileModels::rope(mm::Vec3 from, mm::Vec3 to, float slack, float distance, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    constexpr float LINK_METRES = 0.3f;
    constexpr int MOST_LINKS = 80;
    const Vec3 way = to - from;
    const float metres = length(way);
    if (metres < LINK_METRES) return;
    const float pitch = std::asin(std::clamp(way.y / metres, -1.0f, 1.0f)), heading = std::atan2(way.x, way.z);
    const int links = std::min(int(metres / LINK_METRES), MOST_LINKS);
    for (int k = 0; k < links; ++k) {
        const float along = (float(k) + 0.5f) / float(links);
        const Mat4 link = propTransform({ProjectileProp::Slug, 1.0f}, from + way * along - Vec3{0, slack * metres * 4.0f * along * (1.0f - along), 0}, heading, pitch, k % 2 ? 0.5f * PI : 0.0f);
        draw(ProjectileProp::Slug, link * Mat4::scale({0.55f, 0.55f, 2.2f}), distance, out);
    }
}

/** Everything that still holds a body after the hook has bitten: the live rope, the ropes of the drones, the chain to the next one, the coils around the chest. */
void ProjectileModels::appendFetters(const WorldSim& sim, const Actor& a, float distance, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    constexpr float SLACK = 0.02f, COIL = 0.5f;
    const SkillEffects& fx = a.fx;
    const Vec3 knot = ropeKnot(a);
    const bool live = fx.tetherTime > 0;
    if (const Actor* by = live || fx.ropeTime > 0 ? sim.find(live ? fx.tetherBy : fx.ropeBy) : nullptr) {
        const SkillDef* running = runningAbility(*by);
        const bool onHook = running && running->motion.mode == MotionMode::Grapple && by->ability.hooked == a.id && by->ability.time <= running->motion.end;
        if (!onHook) {
            const Vec3 from = ropeSource(sim, *by, a);
            rope(from, knot, SLACK, distance, out);
            draw(ProjectileProp::Hook, propTransform({ProjectileProp::Hook, 1.3f}, knot, std::atan2(knot.x - from.x, knot.z - from.z), 0, 0), distance, out);
        }
    }
    if (fx.exposeTime <= 0 || !a.alive()) return;
    constexpr int LINKS = 14;
    for (int k = 0; k < LINKS; ++k) {
        const float turn = 2 * PI * 2 * float(k) / LINKS, height = (0.95f + 0.4f * float(k) / LINKS) * a.anim.scale;
        const Mat4 link = propTransform({ProjectileProp::Slug, 1.0f}, a.anim.pos + Vec3{std::sin(turn) * COIL * a.anim.scale, height, std::cos(turn) * COIL * a.anim.scale}, turn + 0.5f * PI, 0.1f, 0);
        draw(ProjectileProp::Slug, link * Mat4::scale({0.55f, 0.55f, 0.24f * SLUGS_PER_METRE}), distance, out);
    }
}

void ProjectileModels::appendRope(const WorldSim& sim, const Actor& a, float distance, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    constexpr float THROWN = 0.09f, SHORTEST = 0.3f, SLACK = 0.12f;
    const SkillDef* sk = runningAbility(a);
    if (!sk || a.ride.active() || sk->motion.mode != MotionMode::Grapple || a.ability.time < THROWN || a.ability.time > sk->motion.end) return;
    const Vec3 hand = ropeHand(a);
    const Actor* caught = a.ability.bitten ? sim.find(a.ability.tip ? a.ability.tip : a.ability.hooked) : nullptr;
    const float thrown = std::clamp((a.ability.time - THROWN) / std::max(sk->motion.start - THROWN, 0.01f), 0.0f, 1.0f);
    const Vec3 way = ((caught ? ropeKnot(*caught) : a.ability.hook) - hand) * thrown;
    const float metres = length(way);
    if (metres < SHORTEST) return;
    const float pitch = std::asin(std::clamp(way.y / metres, -1.0f, 1.0f)), heading = std::atan2(way.x, way.z);
    if (a.ability.hangs) draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, ANCHOR_SIZE}, hand + way + Vec3{0, ANCHOR_ABOVE, 0}, heading, 0, 0), distance, out);
    draw(ProjectileProp::Hook, propTransform({ProjectileProp::Hook, 1.3f}, hand + way, heading, pitch, 0), distance, out);
    rope(hand, hand + way, SLACK * (1.0f - thrown), distance, out);
}

namespace {
constexpr float HOOK_SIZE = 1.5f, HOOK_DOWN = 0.5f, CHAIN_METRES = 1.13f * HOOK_SIZE;
mm::Vec3 alongHook(float yaw) { return {std::sin(yaw) * std::cos(HOOK_DOWN), -std::sin(HOOK_DOWN), std::cos(yaw) * std::cos(HOOK_DOWN)}; }
}  // namespace

WinchLine winchLine(const WorldSim& sim, const AbilityZone& winch) {
    using namespace mm;
    constexpr float PULLEY_HEIGHT = 0.92f, PULLEY_AHEAD = 0.27f, HOOK_HEIGHT = 0.42f, HOOK_BEYOND = 0.6f;
    const Vec3 ahead{std::sin(winch.yaw), 0, std::cos(winch.yaw)};
    WinchLine line;
    line.pulley = winch.pos + ahead * PULLEY_AHEAD + Vec3{0, PULLEY_HEIGHT, 0};
    line.hook = winch.far + ahead * HOOK_BEYOND + Vec3{0, HOOK_HEIGHT, 0} - alongHook(winch.yaw) * CHAIN_METRES;
    if (winch.hangs) line.hook = winch.far + Vec3{0, HANGS_AT, 0};
    const Actor* owner = winch.settled ? nullptr : sim.find(winch.owner);
    if (owner) line.hook = owner->ability.reeling ? line.pulley : ropeHand(*owner);
    line.middle = (line.pulley + line.hook) * 0.5f;
    for (const Actor& a : sim.actors())
        if (a.ride.zone == winch.serial) line.middle = ropeHand(a), line.held = true;
    return line;
}

void ProjectileModels::appendWinch(const WorldSim& sim, const AbilityZone& zone, float distance, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    constexpr float FOLDS = 0.35f;
    const float left = zoneDef(abilityDef(zone.ability, zone.build), zone.part).life - zone.time;
    const float grown = eased(zone.time / UNFOLD_SECONDS) * eased(left / FOLDS);
    if (grown <= 0.02f) return;
    draw(ProjectileProp::Winch, propTransform({ProjectileProp::Winch, 1.15f * grown}, zone.pos, zone.yaw, 0, 0), distance, out);
    const WinchLine line = winchLine(sim, zone);
    if (line.held) {
        rope(line.pulley, line.middle, 0, distance, out);
        rope(line.middle, line.hook, 0, distance, out);
    } else {
        rope(line.pulley, line.hook, 0.004f, distance, out);
    }
    if (zone.hangs && zone.settled) {
        const Vec3 bob{0, ANCHOR_ABOVE + 0.08f * std::sin(zone.time * 4.0f), 0};
        return draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, ANCHOR_SIZE * grown}, line.hook + bob, zone.yaw, 0, 0), distance, out);
    }
    if (zone.settled) draw(ProjectileProp::Hook, propTransform({ProjectileProp::Hook, HOOK_SIZE * grown}, line.hook + alongHook(zone.yaw) * CHAIN_METRES, zone.yaw, -HOOK_DOWN, 0), distance, out);
}

void ProjectileModels::appendBombs(const AbilityZone& zone, float distance, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    constexpr float FALL_SECONDS = 0.8f, FROM_METRES = 42.0f, NOSE_DOWN = -1.4f, SMALL = 0.6f;
    const float SIZE = zone.part > 0 ? 2.8f * SMALL : 2.8f;
    const ZoneDef& def = zoneDef(abilityDef(zone.ability, zone.build), zone.part);
    for (int k = zone.bombsFallen; k < bombsOf(zone); ++k) {
        const float left = def.fuse + def.tick * float(k) - zone.time;
        if (left <= 0 || left > FALL_SECONDS) continue;
        const float height = FROM_METRES * left / FALL_SECONDS;
        const Vec3 drift = Vec3{std::sin(zone.yaw), 0, std::cos(zone.yaw)} * (-0.18f * height);
        draw(ProjectileProp::Bomb, propTransform({ProjectileProp::Bomb, SIZE * bombWidth(zone, k)}, bombPlace(zone, k) + drift + Vec3{0, height, 0}, zone.yaw, NOSE_DOWN, left * 3.0f), distance, out);
    }
}

/** Six legs from a body down to the ground; `size` 1 fits a mine. */
void ProjectileModels::appendLegs(const mm::Vec3& middle, const AbilityZone& zone, float size, float distance, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    constexpr int LEGS = 6;
    const float stride = zone.walked * 9.0f;
    for (int k = 0; k < LEGS; ++k) {
        const float turn = zone.yaw + 2 * PI * (float(k) + 0.5f) / LEGS + 0.25f * std::sin(stride + PI * float(k % 2)), lift = 0.06f * std::max(0.0f, std::cos(stride + PI * float(k % 2)));
        const Vec3 hip = middle + Vec3{std::sin(turn) * 0.24f, 0.02f, std::cos(turn) * 0.24f} * size, foot = zone.pos + Vec3{std::sin(turn) * 0.52f, lift, std::cos(turn) * 0.52f} * size;
        const Vec3 leg = foot - hip;
        const float metres = std::max(length(leg), 0.01f);
        draw(ProjectileProp::Slug, propTransform({ProjectileProp::Slug, 1.0f}, (hip + foot) * 0.5f, turn, std::asin(std::clamp(leg.y / metres, -1.0f, 1.0f)), 0) * Mat4::scale({0.45f, 0.45f, SLUGS_PER_METRE * metres}), distance, out);
    }
}

void ProjectileModels::appendMine(const AbilityZone& zone, float grown, float distance, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    constexpr float SIZE = 2.2f, SITS_AT = 0.16f, SPLINTER = 0.62f, LEG_ROOM = 0.14f;
    const ZoneDef& def = zoneDef(abilityDef(zone.ability, zone.build), zone.part);
    const float size = grown * (zone.part == 0 ? 1.0f : SPLINTER), tremble = zone.primed > 0 ? 0.03f * std::sin(zone.time * 90.0f) : 0.0f;
    const float stride = zone.walked * 9.0f, stands = def.crawl > 0 ? LEG_ROOM * eased(zone.time / std::max(def.fuse, 0.1f)) : 0.0f;
    const Vec3 middle = zone.pos + Vec3{tremble, size * (SITS_AT + stands + 0.02f * std::sin(2 * stride)), 0};
    draw(ProjectileProp::Mine, propTransform({ProjectileProp::Mine, SIZE * size}, middle, zone.yaw, 0.5f * PI, 0), distance, out);
    if (stands > 0) appendLegs(middle, zone, size, distance, out);
    if (def.shots <= 0) return;
    const float recoil = 0.05f * std::max(0.0f, 1.0f - 6.0f * zone.sinceTick);
    const Vec3 ahead{std::sin(zone.yaw), 0, std::cos(zone.yaw)};
    draw(ProjectileProp::Slug, propTransform({ProjectileProp::Slug, 1.0f}, middle + Vec3{0, 0.3f * size, 0} + ahead * ((0.16f - recoil) * size), zone.yaw, 0.1f, 0) * Mat4::scale({1.1f * size, 1.1f * size, 0.42f * SLUGS_PER_METRE * size}), distance, out);
}

void ProjectileModels::appendZone(const AbilityZone& zone, const mm::Vec3& camera, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    const float distance = length(zone.pos - camera);
    if (distance > DRAW_METRES) return;
    const float grown = 0.3f + 0.7f * eased(zone.time / UNFOLD_SECONDS);
    if (zone.kind == ZoneKind::Beacon) draw(ProjectileProp::HealingBeacon, propTransform({ProjectileProp::HealingBeacon, grown}, zone.pos, zone.yaw, 0, 0), distance, out);
    if (zone.kind == ZoneKind::Wall) {
        constexpr float SINKING = 0.45f, AUTHORED_HALF_WIDTH = 1.0f;
        const ZoneDef& def = zoneDef(abilityDef(zone.ability, zone.build), zone.part);
        const float up = eased(zone.time / UNFOLD_SECONDS) * eased((def.life - zone.time) / SINKING);
        const float height = std::max(up, 0.02f);
        const Vec3 size{def.radius / AUTHORED_HALF_WIDTH, height, 1.4f};
        const ProjectileProp wall = classOfAbility(zone.ability) == ClassId::Bollwerk ? ProjectileProp::BrassWall : ProjectileProp::IceWall;
        return draw(wall, Mat4::translate(zone.pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, zone.yaw)) * Mat4::scale(size), distance, out);
    }
    if (zone.kind == ZoneKind::Coil) return draw(ProjectileProp::TeslaCoil, propTransform({ProjectileProp::TeslaCoil, grown}, zone.pos, zone.yaw, 0, 0), distance, out);
    if (zone.kind == ZoneKind::Medic) {
        constexpr float MEDIC_SCALE = 1.35f, MEDIC_HEIGHT = 1.9f, MEDIC_BOB = 0.08f;
        const Vec3 hovers{0, MEDIC_HEIGHT * eased(zone.time / DRONE_RISE_SECONDS) + MEDIC_BOB * std::sin(zone.time * 3.1f), 0};
        return draw(ProjectileProp::MedicDrone, propTransform({ProjectileProp::MedicDrone, grown * MEDIC_SCALE}, zone.pos + hovers, zone.yaw, 0, 0), distance, out);
    }
    if (zone.kind == ZoneKind::Airstrike) return appendBombs(zone, distance, out);
    if (zone.kind == ZoneKind::Layer) {
        constexpr float SIZE = 0.85f, LEGS_SIZE = 1.9f;
        const Vec3 middle = zone.pos + Vec3{0, 0.55f * grown + 0.03f * std::sin(zone.walked * 18.0f), 0};
        appendLegs(middle, zone, LEGS_SIZE * grown, distance, out);
        return draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, SIZE * grown}, middle, zone.yaw, 0.0f, 0), distance, out);
    }
    if (zone.kind == ZoneKind::Spotter) {
        constexpr float HIGH = 6.5f, SIZE = 1.35f, RISES = 1.0f;
        const Vec3 at = zone.pos + Vec3{0, 1.5f + (HIGH - 1.5f) * eased(zone.time / RISES) + 0.15f * std::sin(zone.time * 2.6f), 0};
        return draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, SIZE * grown}, at, zone.yaw, -0.25f, 0), distance, out);
    }
    if (zone.kind == ZoneKind::Hauler) {
        constexpr float SIZE = 1.25f, RISES = 0.5f, KICK = 0.35f;
        const Vec3 back = Vec3{std::sin(zone.yaw), 0, std::cos(zone.yaw)} * (-KICK * std::max(0.0f, 1.0f - 4.0f * zone.sinceTick));
        const Vec3 at = zone.pos + back + Vec3{0, HAULER_HEIGHT * eased(zone.time / RISES) + 0.1f * std::sin(zone.time * 3.4f), 0};
        draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, SIZE * grown}, at, zone.yaw, -0.15f, 0), distance, out);
        if (zone.primed <= 0) draw(ProjectileProp::Hook, propTransform({ProjectileProp::Hook, 0.55f}, at - Vec3{0, 0.25f, 0}, zone.yaw, -1.2f, 0), distance, out);
        return;
    }
    if (zone.kind == ZoneKind::Cage) {
        const ZoneDef& def = zoneDef(abilityDef(zone.ability, zone.build), zone.part);
        const float up = eased(zone.time / UNFOLD_SECONDS) * eased((def.life - zone.time) / UNFOLD_SECONDS);
        for (int k = 0; k < CAGE_DRONES; ++k) {
            const Vec3 at = cageCorner(zone.pos, def.radius, zone.time, k);
            draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, 0.7f * std::max(up, 0.05f)}, at + Vec3{0, 0.2f + 2.0f * (1.0f - up), 0}, std::atan2(zone.pos.x - at.x, zone.pos.z - at.z), -0.3f, 0), distance, out);
        }
        return;
    }
    if (zone.kind == ZoneKind::Dud) {
        constexpr float DROPS = 0.35f, FROM = 5.0f, STUCK = 0.42f, SIZE = 2.6f;
        const float own = float(zone.serial % 7), height = FROM * std::max(0.0f, 1.0f - zone.time / DROPS), shaking = zone.primed > 0 ? 0.04f * std::sin(zone.time * 90.0f) : 0.0f;
        return draw(ProjectileProp::Bomb, propTransform({ProjectileProp::Bomb, SIZE}, zone.pos + Vec3{shaking, STUCK + height, 0}, own * 0.9f, -0.75f - 0.07f * own, 0), distance, out);
    }
    if (zone.kind == ZoneKind::Mine) {
        return appendMine(zone, grown, distance, out);
    }
    if (zone.kind == ZoneKind::Screen) {
        constexpr int GUARDS = 4;
        const ZoneDef& def = zoneDef(abilityDef(zone.ability, zone.build), zone.part);
        for (int k = 0; k < GUARDS; ++k) {
            const float turn = 2 * PI * float(k) / GUARDS + 3.2f * zone.time;
            draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, 0.55f * grown}, zone.pos + Vec3{std::sin(turn) * def.radius, 1.2f + 0.3f * std::sin(turn * 2), std::cos(turn) * def.radius}, turn, 0, 0), distance, out);
        }
        return;
    }
    const bool small = zone.kind == ZoneKind::Scout || zone.kind == ZoneKind::Wingman || zone.kind == ZoneKind::Lens;
    if (zone.kind != ZoneKind::Drone && !small) return;
    constexpr float SCOUT_SCALE = 0.6f;
    const float size = small ? grown * SCOUT_SCALE : grown;
    if (zone.kind == ZoneKind::Drone) draw(ProjectileProp::DroneNest, propTransform({ProjectileProp::DroneNest, grown}, zone.pos, zone.yaw, 0, 0), distance, out);
    const float height = 0.25f + (DRONE_HEIGHT - 0.25f) * eased(zone.time / DRONE_RISE_SECONDS) + DRONE_BOB * std::sin(zone.time * 4.0f);
    draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, size}, zone.pos + Vec3{0, height, 0}, zone.yaw + 0.25f * std::sin(zone.time * 1.3f), 0, 0), distance, out);
}

}  // namespace game
