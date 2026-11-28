#include "game/raid_hud.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#include "game/sim/radiation.hpp"
#include "game/sim/raid_view.hpp"
#include "game/sim/world_sim.hpp"
#include "game/ui/raid_layout.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float RADIATION_WARNING_STACKS = 5.0f;
constexpr float PROMPT_Y = 0.64f;
constexpr float HOLD_PANEL_Y = 0.2f;

std::string fmt(const char* f, auto... args) {
    char buf[160];
    std::snprintf(buf, sizeof buf, f, args...);
    return buf;
}

const Actor* findActor(const WorldSim& sim, int id) {
    for (const Actor& a : sim.actors())
        if (a.id == id) return &a;
    return nullptr;
}

float radiationK(float stacks) { return raidhud::radiationFraction(stacks, RAD_MAX); }

void drawFrame(const hud::Kit& K, const raidhud::Box& box, const PartySlot& slot, const Actor* a, bool local) {
    const float u = K.u;
    const bool alive = a && a->alive();
    const ClassDef& cd = classDef(slot.cls);
    const uint32_t rc = hud::roleColor(int(cd.role));
    K.panel(box.x, box.y, box.w, box.h, local ? hud::GOLD : 0u, 0.88f);
    K.b.shape(box.x, box.y, 3 * u, box.h, ShapeStyle{alive ? rc : hud::FAINT, 0, 1.5f * u});
    K.icon(alive ? hud::roleIcon(int(cd.role)) : HudIcon::Skull, box.x + 15 * u, box.y + 11 * u, 15 * u, alive ? rc : hud::FAINT);
    const float textX = box.x + 28 * u, textW = box.w - 36 * u;
    const std::string name = a ? a->name : std::string("?");
    K.text(name, textX, box.y + 4 * u, K.font.fit(name, K.label(11, alive ? hud::TEXT : hud::FAINT), textW, 8 * u));
    const float k = (a && alive) ? a->hp / a->maxHp : 0.0f;
    const float shield = (a && alive) ? a->fx.shield / a->maxHp : 0.0f;
    hud::BarStyle hp{alive ? hud::HP_FRIEND : packColor(70, 70, 70)};
    hp.radius = 2, hp.frame = false;
    K.bar(textX, box.y + 17 * u, textW, 5 * u, k, hp, -1, shield);
    if (!alive) return;
    const float rad = radiationK(a->rad);
    hud::BarStyle rb{raidhud::radiationColour(rad), packColor(10, 14, 10, 200)};
    rb.radius = 1.5f, rb.frame = false;
    K.bar(textX, box.y + 24 * u, textW, 3 * u, rad, rb);
    if (a->rad >= RADIATION_WARNING_STACKS) K.icon(HudIcon::Radiation, box.x + box.w - 10 * u, box.y + 10 * u, 13 * u, raidhud::radiationColour(rad));
}

void prompt(const hud::Kit& K, const char* key, const std::string& text, float cx, float y) {
    const float u = K.u;
    const TextStyle st = K.label(16, hud::TEXT);
    const float kh = 26 * u, tw = K.measure(text, st), kw = K.keycapWidth(key, kh);
    const float pw = kw + 12 * u + tw + 36 * u, ph = 44 * u, px = cx - pw / 2;
    K.pill(px, y, pw, ph);
    K.keycap(key, px + 18 * u, y + (ph - kh) / 2, kh, hud::GOLD);
    K.text(text, px + 18 * u + kw + 12 * u, y + ph / 2, TextStyle(st).at(Align::Left, VAlign::Middle));
}

void holdPanel(const hud::Kit& K, const std::string& title, const std::string& detail, float progress, uint32_t colour, float cx, float y) {
    const float u = K.u;
    const float pw = 340 * u, ph = 62 * u, px = cx - pw / 2;
    K.panel(px, y, pw, ph, colour);
    K.text(title, cx, y + 14 * u, K.label(15, colour).at(Align::Center, VAlign::Middle));
    hud::BarStyle bs{colour};
    bs.radius = 3;
    K.bar(px + 18 * u, y + 28 * u, pw - 36 * u, 8 * u, progress, bs);
    K.text(detail, cx, y + 49 * u, K.body(13, hud::DIM).at(Align::Center, VAlign::Middle));
}

int valvesHeld(const InstanceRun& run, int valves) {
    int held = 0;
    for (int v = 0; v < valves && v < RAID_VALVES; ++v) held += run.valveBy[size_t(v)] != 0 ? 1 : 0;
    return held;
}

int partyInside(const WorldSim& sim, Vec2 centre, float radius) {
    int inside = 0;
    for (const Actor& a : sim.actors()) {
        if (!a.instance || a.slot < 0 || !a.alive()) continue;
        inside += length(Vec2{a.anim.pos.x, a.anim.pos.z} - centre) <= radius ? 1 : 0;
    }
    return inside;
}

void drawHoldHints(const hud::Kit& K, const WorldSim& sim, float cx, float y) {
    const InstanceRun& run = sim.run();
    const DungeonLayout& d = *sim.dungeon();
    if (run.overload > 0) {
        int valves = 0;
        for (const RaidSite& s : d.sites) valves += s.kind == RaidSite::CoolantValve && s.boss == run.encounter ? 1 : 0;
        holdPanel(K, "KUEHLVENTILE HALTEN", fmt("%d / %d besetzt \xC2\xB7 noch %.0f s", valvesHeld(run, valves), valves, double(run.overload)),
                  run.valveHold / RAID_VALVE_HOLD_NEEDED, packColor(90, 200, 240), cx, y);
        y += 72 * K.u;
    }
    if (run.ringTime <= 0) return;
    for (const RaidSite& s : d.sites) {
        if (s.kind != RaidSite::ControlRing || s.boss != run.encounter) continue;
        holdPanel(K, "STEUERRING BESETZEN", fmt("%d / %d im Ring \xC2\xB7 noch %.0f s", partyInside(sim, s.pos, s.radius), RAID_RING_CREW, double(run.ringTime)),
                  run.ringHold / RAID_RING_HOLD_NEEDED, packColor(220, 140, 255), cx, y);
        return;
    }
}
}  // namespace

bool raidRunning(const WorldSim& sim) { return sim.run().active && sim.dungeon() && !sim.dungeon()->bossSites.empty(); }

float drawRaidFrames(const hud::Kit& K, const WorldSim& sim, float x, float y) {
    const Party& party = sim.party();
    const raidhud::FrameLayout L = raidhud::frameLayout(K.u, x, y);
    for (int g = 0; g < raidhud::GROUPS; ++g) {
        const raidhud::Box& hb = L.header[size_t(g)];
        K.text(fmt("GRUPPE %d", g + 1), hb.x + 4 * K.u, hb.y + hb.h / 2, K.label(10, hud::GOLD).at(Align::Left, VAlign::Middle));
        K.b.shape(hb.x + 64 * K.u, hb.y + hb.h / 2, hb.w - 64 * K.u, std::max(1.0f, K.u), ShapeStyle{hud::withAlpha(hud::GOLD_DEEP, 0.5f)});
    }
    for (int i = 0; i < PARTY_SIZE; ++i) {
        const PartySlot& slot = party.slots[size_t(i)];
        if (slot.kind == PartySlot::Kind::Empty) continue;
        const Actor* a = findActor(sim, slot.actorId);
        drawFrame(K, L.frame[size_t(i)], slot, a, a && a->id == sim.actors()[0].id);
    }
    return L.bottom;
}

void drawRadiationMeter(const hud::Kit& K, const Actor& player, float x, float y, float w) {
    const float u = K.u;
    const float k = radiationK(player.rad);
    const uint32_t colour = raidhud::radiationColour(k);
    K.icon(HudIcon::Radiation, x + 9 * u, y + 7 * u, 18 * u, k > 0 ? colour : hud::FAINT);
    hud::BarStyle bs{colour, packColor(10, 14, 10, 210)};
    bs.radius = 2;
    bs.segments = int(RAD_MAX);
    K.bar(x + 24 * u, y + 2 * u, w - 24 * u, 10 * u, k, bs);
    K.text(fmt("%.1f", double(player.rad)), x + w - 6 * u, y + 7 * u, K.number(10).at(Align::Right, VAlign::Middle));
}

void drawRaidBanner(const hud::Kit& K, const WorldSim& sim, int w, int h) {
    const InstanceRun& run = sim.run();
    if (!run.banner || run.bannerTime <= 0) return;
    const float alpha = raidBannerAlpha(run.bannerTime);
    const float u = K.u, cx = float(w) / 2, y = float(h) * 0.16f;
    K.band(y - 50 * u, 100 * u, float(w), alpha);
    K.text(run.banner, cx, y, K.title(40, hud::withAlpha(hud::GOLD, alpha)).at(Align::Center, VAlign::Middle));
    K.ornament(cx, y + 36 * u, 480 * u, hud::withAlpha(hud::GOLD_DEEP, alpha));
}

void drawRaidPrompts(const hud::Kit& K, const WorldSim& sim, int w, int h) {
    const float cx = float(w) / 2;
    if (!raidRunning(sim)) return;
    drawHoldHints(K, sim, cx, float(h) * HOLD_PANEL_Y + 110 * K.u);
    const Actor& p = sim.actors()[0];
    if (p.alive() && sim.purgeVentNear(p) >= 0) prompt(K, "E", "Entlueften", cx, float(h) * PROMPT_Y);
}

void drawEncounterLabel(const hud::Kit& K, const WorldSim& sim, float cx, float y) {
    const InstanceRun& run = sim.run();
    const int total = int(sim.dungeon()->bossSites.size());
    K.text(fmt("BEGEGNUNG %d / %d", std::min(run.encounter + 1, total), total), cx, y, K.label(11, hud::GOLD).at(Align::Center, VAlign::Baseline));
}

float drawEncounterObjective(const hud::Kit& K, const WorldSim& sim, float x, float y, float w) {
    const InstanceRun& run = sim.run();
    const DungeonLayout& d = *sim.dungeon();
    const float u = K.u;
    const int total = int(d.bossSites.size());
    const int site = std::min(run.encounter, total - 1);
    const bool done = run.bossDead;
    const std::string head = fmt("Begegnung %d / %d \xC2\xB7 %s", std::min(run.encounter + 1, total), total, raidBossName(d.bossSites[size_t(site)].boss));
    K.diamond(x + 6 * u, y + 7 * u, 11 * u, done ? hud::GOOD : hud::GOLD);
    K.text(head, x + 20 * u, y, K.font.fit(head, K.body(14, done ? hud::GOOD : hud::TEXT), w - 20 * u, 10 * u));
    const char* goal = done ? "Reaktor gesichert" : raidObjective(run, d.bossSites[size_t(site)].boss);
    K.text(goal, x + 20 * u, y + 20 * u, K.font.fit(goal, K.body(13, hud::DIM), w - 20 * u, 9 * u));
    return 42 * u;
}

}  // namespace game
