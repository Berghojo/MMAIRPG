#include "game/sim/combat_net.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float CORRECTION_FADE = 12.0f;
constexpr size_t MOST_REQUESTS_PER_COMMAND = 16;

Vec2 flat(Vec3 v) { return {v.x, v.z}; }

Vec2 finiteDirection(Vec2 v) {
    if (!std::isfinite(v.x) || !std::isfinite(v.y)) return {};
    const float l = length(v);
    return l > 1.0f ? v * (1.0f / l) : v;
}

PlayerInput withoutPresses(PlayerInput in) {
    in.dodge = in.jump = in.toggleWeapon = in.interact = false;
    in.skill = -1;
    return in;
}

PlayerInput merged(const PlayerInput& skipped, PlayerInput next) {
    next.attack |= skipped.attack;
    next.dodge |= skipped.dodge;
    next.jump |= skipped.jump;
    next.toggleWeapon ^= skipped.toggleWeapon;
    next.interact |= skipped.interact;
    if (next.skill < 0) next.skill = skipped.skill;
    return next;
}

template <class Request>
std::vector<Request> firstOf(const std::vector<Request>& all) {
    return {all.begin(), all.begin() + std::ptrdiff_t(std::min(all.size(), MOST_REQUESTS_PER_COMMAND))};
}

RemoteBody between(const RemoteBody& a, const RemoteBody& b, float t) {
    RemoteBody out = t < 0.5f ? a : b;
    out.anim.pos = a.anim.pos + (b.anim.pos - a.anim.pos) * t;
    out.anim.yaw = a.anim.yaw + std::remainder(b.anim.yaw - a.anim.yaw, 2 * PI) * t;
    if (a.anim.action == b.anim.action && b.anim.actionTime >= a.anim.actionTime) out.anim.actionTime = a.anim.actionTime + (b.anim.actionTime - a.anim.actionTime) * t;
    return out;
}
}  // namespace

PlayerInput sanitizedInput(const PlayerInput& input) {
    PlayerInput in = input;
    in.move = finiteDirection(in.move);
    const Vec2 aim = finiteDirection(in.aim);
    in.aim = length(aim) > 1e-3f ? normalize(aim) : Vec2{};
    if (!std::isfinite(in.aimPoint.x) || !std::isfinite(in.aimPoint.y)) in.hasAimPoint = false, in.aimPoint = {};
    in.aimRise = std::isfinite(in.aimRise) ? std::clamp(in.aimRise, -10.0f, 10.0f) : 0.0f;
    if (in.skill < 0 || in.skill >= SKILL_SLOTS) in.skill = -1;
    if (in.heldSkill < 0 || in.heldSkill >= SKILL_SLOTS) in.heldSkill = -1;
    return in;
}

void CombatServer::receive(const std::vector<CommandPacket>& commands) {
    for (const CommandPacket& c : commands) {
        const uint32_t newest = queue_.empty() ? ack_ : queue_.back().seq;
        if (c.seq <= newest) continue;
        queue_.push_back({c.seq, sanitizedInput(c.input), firstOf(c.evolution), firstOf(c.equipment)});
    }
    while (queue_.size() > LONGEST_QUEUE) {
        const CommandPacket skipped = std::move(queue_.front());
        queue_.pop_front();
        CommandPacket& next = queue_.front();
        next.input = merged(skipped.input, next.input);
        next.evolution.insert(next.evolution.begin(), skipped.evolution.begin(), skipped.evolution.end());
        next.equipment.insert(next.equipment.begin(), skipped.equipment.begin(), skipped.equipment.end());
        ++refused_;
    }
}

void CombatServer::tick() {
    PlayerInput input = withoutPresses(held_);
    if (!queue_.empty()) {
        input = queue_.front().input;
        ack_ = queue_.front().seq;
        for (const EvolutionRequest& wish : queue_.front().evolution) answers_.push_back(sim_.requestEvolution(wish));
        for (const EquipmentRequest& wish : queue_.front().equipment) equipmentAnswers_.push_back(sim_.requestEquipment(wish));
        queue_.pop_front();
        held_ = input;
    }
    sim_.update(NET_TICK, input);
    ++tick_;
    events_.insert(events_.end(), sim_.events().begin(), sim_.events().end());
}

std::optional<DistrictNews> CombatServer::districtNews() {
    const DistrictWorld* world = sim_.districts();
    if (!world || !sim_.map() || (newsAt_ && tick_ - *newsAt_ < DISTRICT_TICKS)) return std::nullopt;
    newsAt_ = tick_;
    DistrictNews news;
    news.map = sim_.map()->id;
    news.here = world->status(news.map);
    news.fight = sim_.colossus();
    const std::string receiver = sim_.player().name;
    std::erase_if(news.here.contributions, [&](const auto& entry) { return entry.first != receiver; });
    if (briefAt_ && tick_ - *briefAt_ < BRIEF_TICKS) return news;
    briefAt_ = tick_;
    for (const DistrictDef& def : world->catalog().districts) {
        const DistrictStatus& s = world->status(def.map);
        if (def.map != news.map) news.others.push_back({def.map, s.phase, s.progress, s.duration, s.cycle, s.outcome});
    }
    return news;
}

CombatSnapshot CombatServer::snapshot() {
    CombatSnapshot s;
    s.tick = tick_;
    s.ack = ack_;
    s.self = sim_.player();
    for (const Actor& a : sim_.actors())
        if (a.id != s.self.id && length(flat(a.anim.pos - s.self.anim.pos)) < RELEVANT_METRES) s.others.push_back({a.id, a.anim, a.hp, a.maxHp});
    s.zones = sim_.zones();
    s.events.swap(events_);
    s.answers.swap(answers_);
    s.evolution = sim_.progress().evolution;
    s.level = sim_.progress().level;
    s.coins = sim_.progress().coins;
    s.abilityFingerprint = abilityLibrary().fingerprint;
    s.equipment = sim_.equipment().state();
    s.equipmentAnswers.swap(equipmentAnswers_);
    s.legendaryFingerprint = legendaryCatalog().fingerprint;
    const Vec2 here = flat(s.self.anim.pos);
    for (const Telegraph& t : sim_.telegraphs())
        if (length(t.center - here) < RELEVANT_METRES) s.telegraphs.push_back(t);
    s.worldEvents = sim_.worldEvents();
    s.district = districtNews();
    return s;
}

std::vector<CommandPacket> CombatClient::step(const PlayerInput& input) {
    pending_.push_back({++seq_, sanitizedInput(input), std::move(wishes_), std::move(gearWishes_)});
    wishes_.clear();
    gearWishes_.clear();
    sim_.predictPlayer(NET_TICK, pending_.back().input);
    predicted_ = sim_.events();
    clock_ += 1;
    offset_ = offset_ * std::exp(-NET_TICK * CORRECTION_FADE);
    const size_t first = pending_.size() > RESENT_COMMANDS ? pending_.size() - RESENT_COMMANDS : 0;
    return {pending_.begin() + std::ptrdiff_t(first), pending_.end()};
}

void CombatClient::followDistricts(const DistrictNews& news) {
    if (!world_) return;
    world_->follow(news.map, news.here);
    for (const DistrictBrief& b : news.others) {
        DistrictStatus s = world_->status(b.map);
        s.phase = b.phase, s.progress = b.progress, s.duration = b.duration, s.elapsed = b.progress * b.duration;
        s.cycle = b.cycle, s.outcome = b.outcome;
        world_->follow(b.map, s);
    }
    sim_.replicateColossus(news.fight);
}

void CombatClient::receive(const CombatSnapshot& snapshot) {
    if (snapshot.tick <= newest_) return;
    newest_ = snapshot.tick;
    if (history_.empty()) clock_ = float(snapshot.tick);
    history_.push_back(snapshot);
    if (history_.size() > KEPT_SNAPSHOTS) history_.pop_front();
    const Vec3 shown = shownPosition();
    while (!pending_.empty() && pending_.front().seq <= snapshot.ack) pending_.pop_front();
    sameAbilities_ = snapshot.abilityFingerprint == abilityLibrary().fingerprint && snapshot.legendaryFingerprint == legendaryCatalog().fingerprint;
    answers_ = snapshot.answers;
    equipmentAnswers_ = snapshot.equipmentAnswers;
    sim_.player() = snapshot.self;
    sim_.followServer(snapshot.evolution, snapshot.level, snapshot.coins);
    sim_.followEquipment(snapshot.equipment);
    sim_.followWorld(snapshot.worldEvents, snapshot.telegraphs);
    if (snapshot.district) followDistricts(*snapshot.district);
    for (const CommandPacket& c : pending_) sim_.predictPlayer(NET_TICK, c.input);
    offset_ = shown - sim_.player().anim.pos;
    lastCorrection_ = length(offset_);
    if (lastCorrection_ > TELEPORT_DISTANCE) offset_ = {};
}

Vec3 CombatClient::shownPosition() { return sim_.player().anim.pos + offset_; }

std::vector<RemoteBody> CombatClient::shownBodies() const {
    if (history_.empty()) return {};
    const float at = std::min(clock_, float(history_.back().tick)) - INTERPOLATION_TICKS;
    size_t later = 0;
    while (later + 1 < history_.size() && float(history_[later].tick) < at) ++later;
    const CombatSnapshot& b = history_[later];
    const CombatSnapshot& a = history_[later > 0 ? later - 1 : 0];
    const float span = float(b.tick) - float(a.tick);
    const float t = span > 0 ? std::clamp((at - float(a.tick)) / span, 0.0f, 1.0f) : 1.0f;
    std::vector<RemoteBody> shown;
    for (const RemoteBody& to : b.others) {
        const auto from = std::find_if(a.others.begin(), a.others.end(), [&](const RemoteBody& o) { return o.id == to.id; });
        shown.push_back(from == a.others.end() ? to : between(*from, to, t));
    }
    return shown;
}

}  // namespace game
