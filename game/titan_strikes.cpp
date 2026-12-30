#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/content/asset_paths.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float SEEN_METRES = 220.0f, GATHER_UNIT = 13.0f, GATHER_TALLER = 1.8f, STANDING_FADE = 0.5f;
constexpr size_t MOST_SPARKS = 2600, MOST_TITAN_SHAPES = 900;
constexpr float FLASH_METRES = 26.0f, FLASH_LIFE = 0.55f, FLASH_FORCE = 5.0f, STRIKE_SHAKE = 1.0f, SHAKE_METRES = 150.0f;
constexpr float CARRIER_LIGHT_METRES = 9.0f, TRAIL_PER_SECOND = 45.0f;
constexpr float GHOST_COVER = 0.62f, GHOST_REACH = 60.0f;
constexpr float CRATER_SHARE = 0.62f, WIDEST_FURROW = 22.0f, FURROW_STEP = 7.0f;
constexpr int FURROW_PUFFS = 16;
constexpr float LANE_UNIT = 1.4f, GROWN_ROOTS_DEPTH = 5.0f, DISC_GLOW = 0.8f, ROOTS_FADE_SECONDS = 0.8f, WAITING_ROUND_SHARE = 0.16f, DISC_FADE_PER_SECOND = 1.6f;
constexpr float CHIP_FALL = 13.0f, GLOW_FALL = 8.0f, DUST_FALL = 0.12f;

Vec2 heading(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
std::string carrierPath(const std::string& model) { return "models/" + model + ".glb"; }
}

StrikeArea strikeAreaOf(const Telegraph& t) {
    StrikeArea a;
    a.form = t.shape == Telegraph::Ring ? StrikeArea::Ring : t.shape == Telegraph::Cone || t.shape == Telegraph::Lane ? StrikeArea::Beam : StrikeArea::Disc;
    a.attack = t.attack, a.echo = t.echo;
    a.centre = t.center;
    a.radius = t.radius, a.inner = t.inner, a.yaw = t.yaw;
    a.width = t.shape == Telegraph::Lane ? LANE_UNIT * t.width : std::max(1.0f, std::tan(t.halfAngle) * t.radius);
    a.bend = t.shape == Telegraph::Lane ? t.bend : 0.0f;
    a.left = t.windup - t.time, a.whole = t.windup, a.arming = t.arming;
    return a;
}

float strikeSeed(const StrikeArea& a) { return a.centre.x * 0.137f + a.centre.y * 0.071f + a.inner * 0.31f; }

void Game::prepareTitanLook(const ColossalDef& c) {
    if (strikeStage_.titan == c.id) return;
    std::vector<std::string> problems;
    strikeStage_ = StrikeStage{};
    strikeStage_.titan = c.id;
    strikeStage_.look = loadTitanLook(resolveAssetDir("effects/titans"), c, problems);
    for (const std::string& problem : problems) std::printf("Titaneffekt: %s\n", problem.c_str());
    const uint32_t generation = meshes_->generation();
    std::vector<std::string> models;
    for (const StrikeLook& strike : strikeStage_.look.strikes)
        for (const std::string& model : {strike.carrier.model, strike.growth.model})
            if (!model.empty()) models.push_back(carrierPath(model));
    pbrBank_.stock(models, *meshes_, renderer_->pbrMaterials());
    if (meshes_->generation() != generation) renderer_->rebindMeshPool();
}

void Game::layOut(const EffectLayer& layer, const StrikeArea& area, std::vector<StrikeSpot>& spots) const {
    const int items = itemsOf(layer, area);
    spots.clear();
    for (int k = 0; k < items; ++k) {
        spots.push_back(spotOf(layer, area, k, items));
        spots.back().at.y = sim_->floorAt({spots.back().at.x, spots.back().at.z});
    }
}

void Game::scatterStrikeSparks(const StrikeSparks& sparks, const TitanLook& look, const StrikeArea& area) {
    const float unit = area.unit();
    const auto throwOne = [&](float rise, float spread) {
        const Vec2 out = heading(float(fx_.range(0, 2 * PI)));
        const float away = area.form == StrikeArea::Ring ? area.middle() : unit * float(fx_.range(0, 0.7));
        const Vec2 at = area.centre + out * away;
        const float force = sparks.speed * float(fx_.range(0.4, 1.0));
        return std::pair{Vec3{at.x, sim_->floorAt(at) + 0.5f * sparks.size, at.y}, Vec3{out.x * force * spread, force * rise, out.y * force * spread}};
    };
    for (int k = 0; k < sparks.glowing && sparks_.size() < MOST_SPARKS; ++k) {
        const auto [at, way] = throwOne(1.0f, 0.7f);
        sparks_.push_back({at, way, float(fx_.range(0.7, 1.6)), 0, sparks.size * float(fx_.range(0.07, 0.2)), look.ember * 0.35f, true, GLOW_FALL, 0.05f});
    }
    for (int k = 0; k < sparks.chips && sparks_.size() < MOST_SPARKS; ++k) {
        const auto [at, way] = throwOne(1.1f, 0.6f);
        sparks_.push_back({at, way, float(fx_.range(0.9, 1.8)), 0, sparks.size * float(fx_.range(0.12, 0.38)), Vec3{0.20f, 0.18f, 0.16f} * float(fx_.range(0.6, 1.3)), false, CHIP_FALL});
    }
    for (int k = 0; k < sparks.dust && sparks_.size() < MOST_SPARKS; ++k) {
        const auto [at, way] = throwOne(0.18f, 0.55f);
        sparks_.push_back({at, way, float(fx_.range(1.6, 3.4)), 0, sparks.size * float(fx_.range(0.9, 2.2)), (look.smoke + Vec3{0.42f, 0.38f, 0.33f}) * 0.5f, false, DUST_FALL});
    }
}

void Game::landStrike(const ColossalDef& c, const StrikeArea& area) {
    const StrikeLook* strike = strikeStage_.look.find(c.attacks[size_t(area.attack)].id);
    if (!strike) return;
    StrikeStage::Landed landed;
    landed.look = strike;
    landed.area = area;
    for (const EffectLayer& layer : strike->impact) layOut(layer, area, landed.spots.emplace_back());
    landed.life = std::max({lastingSeconds(strike->impact), lingersFor(strike->carrier), strike->growth.model.empty() ? 0.0f : strike->growth.seconds});
    strikeStage_.landed.push_back(std::move(landed));
    if (drama_.level() != DramaLevel::Off) scatterStrikeSparks(strike->sparks, strikeStage_.look, area);
    const Vec3 at{area.centre.x, sim_->floorAt(area.centre) + 2.5f, area.centre.y};
    const float distance = std::max(0.0f, length(at - camera_.eye) - (area.form == StrikeArea::Ring ? area.middle() : 0.0f));
    shake_ = std::min(1.0f, shake_ + STRIKE_SHAKE * std::max(0.0f, 1.0f - distance / SHAKE_METRES));
    if (c.attacks[size_t(area.attack)].destruction > 0 && !area.lasting() && area.echo == 0) breakGround(c.attacks[size_t(area.attack)], area);
    if (area.form == StrikeArea::Disc) flashLights_.push_back({at, FLASH_METRES, strikeStage_.look.ember * FLASH_FORCE, 0, FLASH_LIFE});
}

void Game::tearGround(const Breach& breach) {
    if (breaches_.size() >= MOST_BREACHES) breaches_.erase(breaches_.begin());
    breaches_.push_back(breach);
}

void Game::ploughGround(const StrikeArea& lane, bool dusty) {
    const Vec2 way = heading(lane.yaw), aside{way.y, -way.x};
    const float half = std::min(lane.width, WIDEST_FURROW) * CRATER_SHARE;
    int heap = 0;
    for (float along = lane.inner + half; along < lane.radius; along += FURROW_STEP, ++heap) {
        const Vec2 middle = lane.centre + way * along + aside * laneSway(along, lane.inner, lane.bend);
        const float beside = (heap % 2 ? 1.0f : -1.0f) * half * float(fx_.range(0.15, 1.0));
        tearGround({middle + aside * beside, float(fx_.range(0.7, 1.5)), heap % 3 ? "structures/house_rubble_wall" : "structures/house_rubble_roof"});
        const float floor = sim_->floorAt(middle);
        for (int k = 0; dusty && k < FURROW_PUFFS && sparks_.size() < MOST_SPARKS; ++k) {
            const float side = float(fx_.range(-1.0, 1.0)), thrown = float(fx_.range(0.3, 1.0));
            const bool chip = k % 3 == 0;
            sparks_.push_back({Vec3{middle.x, floor + 0.4f, middle.y} + Vec3{aside.x, 0, aside.y} * (side * half), Vec3{aside.x * side, 0, aside.y * side} * (9.0f * thrown) + Vec3{way.x, 0, way.y} * 5.0f + Vec3{0, thrown * (chip ? 13.0f : 5.0f), 0},
                               float(fx_.range(2.2, 5.0)), 0, chip ? float(fx_.range(0.2, 0.6)) : float(fx_.range(4.0, 9.0)), Vec3{0.46f, 0.42f, 0.36f} * (chip ? 0.6f : 1.0f), false, chip ? CHIP_FALL : DUST_FALL});
        }
    }
}

void Game::breakGround(const ColossalAttackDef& attack, const StrikeArea& area) {
    if (area.form == StrikeArea::Beam) return ploughGround(area, false);
    if (area.form == StrikeArea::Ring) return;
    tearGround({area.centre, area.radius * CRATER_SHARE});
    const Telegraph wake = wakeBeyond(attack, sim_->colossus().at, area.centre, area.radius);
    if (wake.radius <= 0) return;
    StrikeArea furrow;
    furrow.form = StrikeArea::Beam;
    furrow.centre = wake.center, furrow.yaw = wake.yaw, furrow.inner = wake.inner, furrow.radius = wake.radius, furrow.width = wake.width;
    ploughGround(furrow, drama_.level() != DramaLevel::Off);
}

void Game::submitGhost(const std::string& path, const Mat4& place, float scale, float share) {
    const size_t first = renderer_->pbrItems.size();
    const uint32_t cover = uint32_t(std::clamp(share, 0.0f, 1.0f) * GHOST_COVER * 127.0f), pale = 100;
    submitModel(path, place, scale, PBR_FADING | cover << PBR_FLASH_SHIFT | pale << PBR_HEAT_SHIFT | PBR_ICE);
    for (size_t k = first; k < renderer_->pbrItems.size(); ++k) renderer_->pbrItems[k].castsShadow = false;
}

void Game::showDouble(const ColossalDef& c, const StrikeLook& strike, Vec3 at, float share) {
    const StrikeCarrier& carrier = strike.carrier;
    const Vec3 body = titanStage_.root.transformPoint({0, -c.legs.hip, 0});
    const Mat4 beside = Mat4::translate(at) * Mat4::scale({carrier.scale, carrier.scale, carrier.scale}) * Mat4::translate(-body);
    for (size_t i = 0; i < c.figure.size() && i < titanStage_.placed.size(); ++i)
        if (hangsOn(c.figure, i, strike.source)) submitGhost(carrierPath(c.figure[i].model), beside * titanStage_.placed[i], carrier.scale * GHOST_REACH, share);
    renderer_->dynamicLights.push_back({at + Vec3{0, 4, 0}, CARRIER_LIGHT_METRES * 2.0f, strikeStage_.look.ember * share, 0.0f});
}

void Game::showPassing(const StrikeCarrier& carrier, Vec3 to, float left) {
    const Vec2 way = passingWay(to);
    const float grown = carrier.scale * std::max(0.02f, shownShare(carrier, left));
    submitModel(carrierPath(carrier.model), carrierAt(carrier, {}, to, left), std::atan2(way.x, way.y), grown, PBR_LOOMING);
}

void Game::showLingering(const ColossalDef& c, const StrikeLook& strike, const StrikeArea& area, float left) {
    const StrikeCarrier& carrier = strike.carrier;
    const Vec3 to{area.centre.x, sim_->floorAt(area.centre), area.centre.y};
    if (carrier.way == CarrierWay::Doubles) showDouble(c, strike, to, shownShare(carrier, left));
    if (carrier.way == CarrierWay::Passes) showPassing(carrier, to, left);
}

void Game::showGrowth(const StrikeGrowth& growth, const StrikeArea& area, float age) {
    if (growth.model.empty() || age >= growth.seconds) return;
    const float grown = grownShare(age, growth.seconds), step = growth.gap * growth.scale;
    const Vec2 way = heading(area.yaw), aside{way.y, -way.x};
    GroundMarker path;
    path.shape = GroundMarker::Lane, path.figure = GroundFigure::Roots, path.backdrop = true;
    path.center = {area.centre.x, sim_->floorAt(area.centre), area.centre.y};
    path.radius = area.radius, path.inner = area.inner, path.yaw = area.yaw, path.width = area.width, path.bend = area.bend;
    path.color = strikeStage_.look.main * std::min(1.0f, (growth.seconds - age) / ROOTS_FADE_SECONDS), path.progress = 1;
    renderer_->markers.push_back(path);
    const auto middleAt = [&](float along) { return area.centre + way * along + aside * laneSway(along, area.inner, area.bend); };
    for (float along = area.inner + 0.5f * step; along < area.radius; along += step) {
        const Vec2 at = middleAt(along), onward = middleAt(along + 1.0f) - middleAt(along - 1.0f);
        const float share = std::clamp(grown * 2.0f - (along - area.inner) / (area.radius - area.inner), 0.0f, 1.0f);
        if (share <= 0) continue;
        submitModel(carrierPath(growth.model), {at.x, sim_->floorAt(at) - (1.0f - share) * GROWN_ROOTS_DEPTH * growth.scale, at.y}, std::atan2(onward.x, onward.y), growth.scale, PBR_LOOMING);
    }
}

GroundMarker Game::paintedArea(GroundMarker m, const Telegraph& t) const {
    if (t.attack < 0 || strikeStage_.look.strikes.empty()) return m;
    const DistrictDef* def = sim_->district();
    const Actor* owner = sim_->find(t.owner);
    if (!def || !owner || owner->colossal == NOT_COLOSSAL) return m;
    const ColossalAttackDef& attack = def->colossus.attacks[size_t(t.attack)];
    const StrikeLook* strike = strikeStage_.look.find(attack.id);
    if (!strike || strike->floor == GroundFigure::None) return m;
    m.figure = strike->floor;
    m.color = strikeStage_.look.main * (t.echo > 0 ? DISC_GLOW : 1.0f);
    const float reached = t.arming > 0 ? t.arming : t.windup, begins = reached - ROUND_GAP;
    if (attack.rounds < 2 || reached <= attack.windup + 0.5f * ROUND_GAP) return m;
    if (t.time < begins) m.color = m.color * WAITING_ROUND_SHARE, m.progress = 0;
    else if (t.time < reached) m.progress = (t.time - begins) / ROUND_GAP;
    return m;
}

void Game::layTitanDisc(float dt) {
    const DistrictDef* def = sim_->district();
    TitanDisc& disc = strikeStage_.disc;
    const StrikeLook* strike = nullptr;
    float reach = 0;
    if (def)
        for (const Telegraph& t : sim_->telegraphs()) {
            const Actor* owner = sim_->find(t.owner);
            if (t.attack < 0 || !owner || owner->colossal == NOT_COLOSSAL) continue;
            const StrikeLook* look = strikeStage_.look.find(def->colossus.attacks[size_t(t.attack)].id);
            if (look && look->disc != GroundFigure::None) strike = look, reach = std::max(reach, t.radius);
        }
    if (strike) disc.figure = strike->disc, disc.radius = std::max(reach, disc.shown > 0 ? disc.radius : 0.0f);
    disc.shown = std::clamp(disc.shown + (strike ? dt : -dt) * DISC_FADE_PER_SECOND, 0.0f, 1.0f);
    if (disc.shown <= 0) return void(disc.radius = 0);
    const ColossalFight& fight = sim_->colossus();
    GroundMarker m;
    m.center = {fight.at.x, sim_->floorAt(fight.at), fight.at.y};
    m.radius = disc.radius;
    m.color = strikeStage_.look.ember * (DISC_GLOW * disc.shown);
    m.progress = disc.shown;
    m.figure = disc.figure;
    m.backdrop = true;
    renderer_->markers.push_back(m);
}

void Game::showCarrier(const StrikeCarrier& carrier, const StrikeArea& area, Vec3 from, float dt) {
    if (carrier.way == CarrierWay::None || area.lasting() || area.left > carrier.lead || area.echo > 0) return;
    const Vec3 to{area.centre.x, sim_->floorAt(area.centre), area.centre.y}, at = carrierAt(carrier, from, to, area.left);
    submitModel(carrierPath(carrier.model),
                Mat4::translate(at) * Mat4::rotate(Quat::axisAngle(normalize(Vec3{1, 0.5f, 0.3f}), (carrier.lead - area.left) * carrier.spin + strikeSeed(area))) * Mat4::scale({carrier.scale, carrier.scale, carrier.scale}), carrier.scale,
                PBR_LOOMING);
    const TitanLook& look = strikeStage_.look;
    if (carrier.glows) renderer_->dynamicLights.push_back({at, CARRIER_LIGHT_METRES, look.ember * 1.6f, 0.0f});
    const int puffs = int(TRAIL_PER_SECOND * std::min(dt, 0.1f) + float(fx_.range(0, 1)));
    for (int k = 0; k < puffs && sparks_.size() < MOST_SPARKS; ++k) {
        const Vec3 off{float(fx_.range(-0.6, 0.6)), float(fx_.range(-0.4, 0.8)), float(fx_.range(-0.6, 0.6))};
        if (carrier.smokes) sparks_.push_back({at + off, off * 0.6f, float(fx_.range(0.9, 1.8)), 0, float(fx_.range(0.6, 1.3)), look.smoke, false, 0});
        if (carrier.glows) sparks_.push_back({at + off, off * 1.4f, float(fx_.range(0.5, 1.1)), 0, float(fx_.range(0.12, 0.3)), look.ember * 0.3f, true, 0.6f});
    }
}

void Game::showGathering(const ColossalDef& c, const ColossalFight& fight) {
    if (fight.strikeIn <= 0 || fight.lastAttack < 0) return;
    const StrikeLook* strike = strikeStage_.look.find(c.attacks[size_t(fight.lastAttack)].id);
    if (!strike) return;
    const Vec3 at = titanPieceAt(c, strike->source);
    StrikeArea here;
    here.centre = {at.x, at.z}, here.radius = GATHER_UNIT;
    std::vector<StrikeSpot>& spots = strikeStage_.spots;
    LayerMoment now;
    now.age = 1.0f - fight.strikeIn / std::max(0.1f, fight.strikeOf);
    for (EffectLayer layer : strike->gather) {
        spots.clear();
        const int items = itemsOf(layer, here);
        for (int k = 0; k < items; ++k) spots.push_back(spotOf(layer, here, k, items)), spots.back().at.y = at.y;
        layer.height = {layer.height.from * GATHER_TALLER, layer.height.to * GATHER_TALLER};
        const bool rises = layer.kind == EffectKind::Stream || layer.kind == EffectKind::Pillar;
        if (rises) layer.lift -= 0.35f * layer.height.to;
        now.age = (1.0f - fight.strikeIn / std::max(0.1f, fight.strikeOf)) * (layer.period > 0 ? fight.strikeOf : 1.0f);
        now.strength = std::min(1.0f, (fight.strikeOf - fight.strikeIn) / STANDING_FADE);
        appendLayer(layer, strikeStage_.look, spots.data(), items, GATHER_UNIT, now, renderer_->effects);
    }
}

Vec3 Game::middleOf(const std::string& model) const {
    const UploadedGlb* loaded = pbrBank_.find(carrierPath(model));
    if (!loaded || loaded->parts.empty()) return {};
    const auto widest = std::max_element(loaded->parts.begin(), loaded->parts.end(), [](const UploadedSubmesh& a, const UploadedSubmesh& b) { return a.mesh.radius < b.mesh.radius; });
    return widest->mesh.center;
}

Vec3 Game::titanPieceAt(const ColossalDef& c, const std::string& piece) const {
    for (size_t i = 0; i < c.figure.size() && i < titanStage_.placed.size(); ++i)
        if (c.figure[i].id == piece) return titanStage_.placed[i].transformPoint(middleOf(c.figure[i].model));
    const ColossalFight& fight = sim_->colossus();
    return {fight.at.x, fight.footing - fight.sunk + 0.6f * c.height, fight.at.y};
}

void Game::showStanding(const StrikeLook& strike, const StrikeArea& area) {
    if (!area.stands()) return;
    LayerMoment now;
    now.age = area.whole - area.left - area.arming;
    now.seed = area.form == StrikeArea::Beam ? float(area.attack) : strikeSeed(area);
    now.strength = std::clamp(std::min(now.age, area.left) / STANDING_FADE, 0.0f, 1.0f);
    now.standing = true;
    for (const EffectLayer& layer : strike.standing) {
        layOut(layer, area, strikeStage_.spots);
        appendLayer(layer, strikeStage_.look, strikeStage_.spots.data(), int(strikeStage_.spots.size()), unitOf(layer, area), now, renderer_->effects);
    }
}

void Game::showTitanStrikes(const ColossalDef& c, const ColossalFight& fight, float dt) {
    prepareTitanLook(c);
    StrikeStage& stage = strikeStage_;
    stage.areas.clear();
    for (const Telegraph& t : sim_->telegraphs())
        if (t.owner == fight.body && t.attack >= 0) stage.areas.push_back(strikeAreaOf(t));
    for (const StrikeArea& area : stage.watch.landed(stage.areas)) landStrike(c, area);
    if (drama_.level() != DramaLevel::Off) showGathering(c, fight);
    const auto near = [&](const StrikeArea& area) { return length(area.centre - Vec2{camera_.eye.x, camera_.eye.z}) < SEEN_METRES + area.radius; };
    for (const StrikeArea& area : stage.areas) {
        const StrikeLook* strike = near(area) ? stage.look.find(c.attacks[size_t(area.attack)].id) : nullptr;
        if (!strike || renderer_->effects.size() > MOST_TITAN_SHAPES) continue;
        if (lingersFor(strike->carrier) <= 0) showCarrier(strike->carrier, area, titanPieceAt(c, strike->source), dt);
        else if (area.left <= strike->carrier.lead && area.echo == 0) showLingering(c, *strike, area, area.left);
        showStanding(*strike, area);
    }
    for (StrikeStage::Landed& landed : stage.landed) {
        landed.age += dt;
        if (!near(landed.area) || renderer_->effects.size() > MOST_TITAN_SHAPES) continue;
        if (landed.area.echo == 0 && landed.age < lingersFor(landed.look->carrier)) showLingering(c, *landed.look, landed.area, -landed.age);
        showGrowth(landed.look->growth, landed.area, landed.age);
        LayerMoment now;
        now.age = landed.age, now.seed = strikeSeed(landed.area), now.strength = landed.area.echo > 0 ? 0.6f : 1.0f;
        for (size_t k = 0; k < landed.look->impact.size(); ++k)
            appendLayer(landed.look->impact[k], stage.look, landed.spots[k].data(), int(landed.spots[k].size()), unitOf(landed.look->impact[k], landed.area), now, renderer_->effects);
    }
    std::erase_if(stage.landed, [](const StrikeStage::Landed& landed) { return landed.age > landed.life; });
}

void Game::rehearseStrikes(const std::string& attack) { rehearsal_.strikes = attack; }

bool Game::continueStrikes(const ColossalDef& c, const ColossalFight& fight, float dt) {
    if (rehearsal_.strikes.empty()) return false;
    TitanStage& stage = titanStage_;
    stage.clock -= dt;
    if (stage.clock > 0 || fight.rising > 0) return true;
    for (size_t tried = 0; tried < c.attacks.size(); ++tried) {
        const size_t next = stage.rehearsed++ % c.attacks.size();
        if (rehearsal_.strikes != "alle" && rehearsal_.strikes != c.attacks[next].id) continue;
        const TitanClip* clip = stage.clips.find(c.attacks[next].id);
        if (!rehearsal_.heroAt) rehearsal_.heroAt = sim_->player().anim.pos;
        sim_->player().anim.pos = *rehearsal_.heroAt;
        sim_->rehearseColossalAttack(int(next));
        stage.clock = (clip ? clip->windup + clip->ends : c.attacks[next].windup + 3.0f) + REHEARSAL_GAP;
        std::printf("Titanschlag: %s %.2f\n", c.attacks[next].id.c_str(), double(stage.clock));
        break;
    }
    return true;
}

}
