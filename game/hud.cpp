// HUD and pause-menu drawing (Game members). The look lives in game/ui/hud_kit.*: smoked-glass panels with
// brass edges, Cinzel for names and titles, Barlow Semi Condensed for labels and numbers, procedural icons.
// Layout sizes are 1080p pixels scaled by the kit's `u` (K.px). Every element goes through the one SpriteBatch.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "game/crowd.hpp"    // NPC
#include "game/game.hpp"
#include "game/minimap.hpp"  // MINIMAP
#include "game/raid_hud.hpp"
#include "game/ui/controls.hpp"

namespace game {
using namespace mm;

namespace {
std::string fmt(const char* f, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, args...);
    return buf;
}
std::string clockText(float t) { return fmt("%02d:%02d", int(t) / 60, int(t) % 60); }

/** The controls page's columns: groups up to Party on the left, the rest on the right. */
int controlsColumn(ControlGroup g) { return g <= ControlGroup::Party ? 0 : 1; }
/** Lines of a controls column: one per group heading plus one per listed binding (keyLabel set). */
int controlsLines(int column, int& groups) {
    int n = 0;
    groups = 0;
    for (int g = 0; g < int(ControlGroup::Count); ++g) {
        if (controlsColumn(ControlGroup(g)) != column) continue;
        ++groups;
        for (const ControlBinding& b : controlBindings()) n += b.group == ControlGroup(g) && b.keyLabel ? 1 : 0;
    }
    return n;
}
const char* menuTitle(MenuPage p) {
    switch (p) {
        case MenuPage::Main: return "Pause";
        case MenuPage::Controls: return "Steuerung";
        case MenuPage::SwapClass: return "Klasse wechseln";
        case MenuPage::Closed: break;
    }
    return "";
}
// controls page metrics (1080p px, times the page's text factor)
constexpr float CTRL_LINE = 27, CTRL_HEAD = 34, CTRL_KEY = 21, CTRL_TEXT = 15;
constexpr int ELEVATOR_METRES_PER_LEVEL = 340;

/** The bottom hint line: key + action pairs from the controls table ("WASD LAUFEN" -> "WASD", "LAUFEN"). */
const std::vector<std::pair<std::string, std::string>>& hintPairs() {
    static const std::vector<std::pair<std::string, std::string>> pairs = [] {
        std::vector<std::pair<std::string, std::string>> out;
        auto add = [&](const ControlBinding& b) {
            if (!b.hint) return;
            const std::string h = b.hint;
            const size_t sp = h.find(' ');
            out.emplace_back(h.substr(0, sp), sp == std::string::npos ? std::string() : h.substr(sp + 1));
        };
        add(controlBinding(Control::Menu));  // the menu key first: it leads to everything else
        for (const ControlBinding& b : controlBindings())
            if (b.id != Control::Menu) add(b);
        return out;
    }();
    return pairs;
}
}  // namespace

void Game::showUi(const std::string& which) {
    const ClassId c = sim_->player().cls;
    const Sex sex = lookSex(sim_->player().look);
    if (which == "gruppe") {
        partyPanel_ = true;
        return;
    }
    if (which == "welt") {
        worldPanel_ = true;
        return;
    }
    if (which.rfind("entwicklung", 0) == 0) {
        openEvolution();
        if (const size_t comma = which.find(','); comma != std::string::npos) evolutionMenu_.selectSlot(std::atoi(which.c_str() + comma + 1) - 1);
        evolutionMenu_.plan(opts_.evolution, sim_->progress().evolution, sim_->progress().level);
        showPlannedAbility();
        return;
    }
    if (which == "held" || which == "farben") {
        openHeroMenu();
        if (which == "farben") openHeroColours();
        return;
    }
    menu_.press(MenuKey::Escape, c, sex);
    if (which == "steuerung") menu_.activate(int(MenuEntry::Controls), c, sex);
    if (which == "klassen") menu_.activate(int(MenuEntry::SwapClass), c, sex);
}

hud::Kit Game::hudKit() const { return hud::Kit{*batch_, *font_, *hudIcons_, hudIconAtlas_, hudScale() / 2}; }

float Game::hpTrail(int id, float k) {
    for (hud::Trail& t : trails_)
        if (t.id == id) {
            if (t.frame != hudFrame_) t.frame = hudFrame_, t.update(k, hudDt_);
            return t.shown;
        }
    trails_.push_back({id, k, 0, hudFrame_});
    return k;
}

void Game::drawHud(int w, int h) {
    ++hudFrame_;
    std::erase_if(trails_, [&](const hud::Trail& t) { return t.frame < hudFrame_ - 2; });  // bars not drawn lately
    for (FloatText& t : texts_) {
        t.age += hudDt_;
        t.pos.y += 0.7f * hudDt_;
    }
    std::erase_if(texts_, [](const FloatText& t) { return t.age > 1.2f; });

    ui_.zoom = 1;
    ui_.x = w / 2.0;
    ui_.y = h / 2.0;
    ui_.prepare(w, h);
    batch_->begin(ui_);
    const hud::Kit K = hudKit();
    const float u = K.u;

    if (evolutionMenu_.isOpen()) {
        ensureSkillIcons(hudScale());
        drawFloatingTexts(K);
        drawEvolution(w, h);
    } else if (hudVisible_) {
        ensureSkillIcons(hudScale());  // skill bar and group panel
        drawTargetHud(K, w, h);
        drawCrosshair(K, w, h);
        drawInstanceHud(K, w, h);
        drawPartyHud(K, w, h);
        drawPlayerHud(K, w, h);
        drawProgressHud(K, w, h);
        drawRewardToasts(K, h);
        drawAnnouncement(K, w, h);
        drawColossusHud(K, w, h);
        drawWorldPanel(K, w, h);
        if (!heroMenu_.isOpen()) drawQuestTracker(K, w);
        if (!heroMenu_.isOpen()) {
            minimap_->draw(K, w, h, camYaw_, *sim_, npcs_.get());
            const MinimapLayout L = minimapLayout(hudScale(), w);
            const std::string zone = sim_->run().active ? dungeon_.name : std::string(map_.info().name);
            K.text(zone, L.cx, L.bottom + 9 * u, K.title(15, hud::GOLD).at(Align::Center));
            const int mins = int(hours_ * 60) % (24 * 60);
            K.text(fmt("%02d:%02d", mins / 60, mins % 60), L.cx, L.bottom + 31 * u, K.body(13, hud::DIM).at(Align::Center));
        }
        if (crowd_ && npcsPopulated_ && crowd_->ready() && !sim_->run().active) crowd_->drawBarks(*npcs_, camera_, K);  // NPC

        // ---- AUDIO: mute / volume toast (bottom right)
        if (muted_ || volumeShown_ > 0) {
            const std::string t = muted_ ? std::string("Ton aus") : fmt("Lautstaerke %.0f %%", double(volume_ * 100));
            const TextStyle st = K.label(14, hud::TEXT);
            const float tw = K.measure(t, st) + 28 * u, th = 30 * u;
            K.pill(float(w) - tw - 24 * u, float(h) - 96 * u, tw, th, muted_ ? 1 : std::min(1.0f, volumeShown_ * 3));
            K.text(t, float(w) - 24 * u - tw / 2, float(h) - 96 * u + th / 2, TextStyle(st).at(Align::Center, VAlign::Middle));
        }
        // ---- /AUDIO
        if (artStyleShown_ > 0) drawArtStyleLabel(K, w);
        if (!sim_->player().alive()) {
            K.band(float(h) * 0.42f - 50 * u, 100 * u, float(w), 1);
            K.text("Ihr seid gefallen", float(w) / 2, float(h) * 0.42f, K.title(58, hud::HOSTILE).at(Align::Center, VAlign::Middle));
            K.ornament(float(w) / 2, float(h) * 0.42f + 44 * u, 420 * u, hud::withAlpha(hud::HOSTILE, 0.8f));
        }
        if (!window_.mouseCaptured() && !menu_.open() && !heroMenu_.isOpen()) {
            const auto& pairs = hintPairs();
            float kh = 17 * u, gap = 14 * u;
            TextStyle st = K.label(11, hud::withAlpha(hud::DIM, 0.95f));
            auto widthOf = [&]() {
                float tw = 0;
                for (const auto& [key, action] : pairs) tw += K.keycapWidth(key, kh) + 5 * u + K.measure(action, st) + gap;
                return tw - gap;
            };
            float total = widthOf();
            if (total > float(w) * 0.96f) {  // narrow window: shrink the whole line
                const float k = float(w) * 0.96f / total;
                kh *= k, gap *= k, st.size *= k;
                total = widthOf();
            }
            float x = float(w) / 2 - total / 2;
            const float y = float(h) - kh - 8 * u;
            for (const auto& [key, action] : pairs) {
                x += K.keycap(key, x, y, kh, hud::TEXT) + 5 * u;
                x += K.text(action, x, y + kh / 2, TextStyle(st).at(Align::Left, VAlign::Middle)) + gap;
            }
        }
    }
    if (profiler_) drawProfiler(K);
    if (heroMenu_.isOpen()) drawHeroMenu(w, h);
    if (menu_.open()) drawPauseMenu(w, h);
    if (travel_.fade() > 0.01f) drawElevatorScreen(K, w, h);
    batch_->end();
}

std::string Game::transitJourneyTitle() const {
    const MapInfo& dst = mapInfo(travel_.to());
    if (travel_.mode() == TransitMode::Train) return fmt("%s  \xC2\xB7  BAHNFAHRT", dst.city);
    const bool down = mapLevel(travel_.to()) < mapLevel(travel_.from());
    return fmt("%s  \xC2\xB7  AUFZUG %s", dst.city, down ? "ABWAERTS" : "AUFWAERTS");
}

std::string Game::transitRouteLine(const MapInfo& src, const MapInfo& dst) const {
    if (travel_.mode() == TransitMode::Train) return fmt("Bahnhof %s  ->  Bahnhof %s", src.name, dst.name);
    const int depth = std::abs(mapLevel(travel_.to()) - mapLevel(travel_.from())) * ELEVATOR_METRES_PER_LEVEL;
    return fmt("%s  ->  %s  \xC2\xB7  %d m Schacht", src.name, dst.name, depth);
}

void Game::drawElevatorScreen(const hud::Kit& K, int w, int h) {
    const float u = K.u;
    const float fade = std::clamp(travel_.fade(), 0.0f, 1.0f);
    K.b.shape(0, 0, float(w), float(h), ShapeStyle{packColor(14, 12, 11, uint8_t(fade * 255.0f))});
    const float a = std::clamp((fade - 0.12f) / 0.88f, 0.0f, 1.0f);
    if (a <= 0.01f) return;
    const float pw = std::min(680 * u, float(w) * 0.86f), ph = 236 * u;
    const float px = float(w) * 0.5f - pw * 0.5f, py = float(h) * 0.5f - ph * 0.5f;
    const float cx = float(w) * 0.5f;
    K.panel(px, py, pw, ph, hud::withAlpha(hud::GOLD, a), a * 0.96f);
    for (const float bx : {px + 12 * u, px + pw - 12 * u})
        for (const float by : {py + 12 * u, py + ph - 12 * u})
            K.diamond(bx, by, 10 * u, hud::withAlpha(hud::GOLD, a), hud::withAlpha(hud::INK, a));
    K.text(transitJourneyTitle(), cx, py + 34 * u, K.label(14, hud::withAlpha(hud::GOLD, a)).at(Align::Center, VAlign::Middle));
    K.ornament(cx, py + 54 * u, pw - 96 * u, hud::withAlpha(hud::GOLD_DEEP, a * 0.9f));
    const MapInfo& dst = mapInfo(travel_.to());
    const MapInfo& src = mapInfo(travel_.from());
    K.text(dst.name, cx, py + 96 * u, K.title(42, hud::withAlpha(hud::TEXT, a)).at(Align::Center, VAlign::Middle));
    K.text(dst.motto, cx, py + 134 * u, K.body(17, hud::withAlpha(hud::GOLD, a * 0.92f)).at(Align::Center, VAlign::Middle));
    K.ornament(cx, py + 158 * u, pw - 140 * u, hud::withAlpha(hud::GOLD_DEEP, a * 0.7f));
    K.text(transitRouteLine(src, dst), cx, py + 178 * u, K.label(13, hud::withAlpha(hud::DIM, a)).at(Align::Center, VAlign::Middle));
    float progress = 0.55f;
    if (travel_.phase() == Travel::Phase::Descending) progress = 0.05f + 0.45f * fade;
    else if (travel_.phase() == Travel::Phase::Arriving) progress = 0.60f + 0.40f * (1.0f - fade);
    hud::BarStyle bs{hud::withAlpha(hud::GOLD, a), hud::withAlpha(packColor(22, 18, 14, 230), a)};
    bs.radius = 2;
    K.bar(px + 64 * u, py + ph - 34 * u, pw - 128 * u, 9 * u, progress, bs);
}

// ---- bottom centre: name, health, Energie pips, skill bar (basic attack, keys 1-5, dodge)
void Game::drawArtStyleLabel(const hud::Kit& K, int w) {
    const float u = K.u;
    const mm::ArtStyle& style = renderer_->settings.style;
    const std::string title = fmt("Bildstil %s: %s", style.key, style.name);
    const TextStyle titleStyle = K.label(15, hud::GOLD);
    const TextStyle summaryStyle = K.body(12, hud::DIM);
    const float width = std::max(K.measure(title, titleStyle), K.measure(style.summary, summaryStyle)) + 40 * u;
    const float height = 52 * u, top = 70 * u, centre = float(w) / 2;
    K.pill(centre - width / 2, top, width, height, std::min(1.0f, artStyleShown_ * 3));
    K.text(title, centre, top + 17 * u, TextStyle(titleStyle).at(Align::Center, VAlign::Middle));
    K.text(style.summary, centre, top + 36 * u, TextStyle(summaryStyle).at(Align::Center, VAlign::Middle));
}

void Game::drawPlayerHud(const hud::Kit& K, int w, int h) {
    const float u = K.u;
    const Actor& p = sim_->player();
    const ClassDef& pc = classDef(p.cls);
    const float slot = 54 * u, small = 44 * u, gap = 6 * u, side = 18 * u;
    const float total = small + side + SKILL_SLOTS * slot + (SKILL_SLOTS - 1) * gap + side + small;
    const float cx = float(w) / 2, x0 = cx - total / 2;
    const float slotY = float(h) - slot - 40 * u;
    const float energyY = slotY - 16 * u, aetherY = energyY - 4 * u - 10 * u, hpY = aetherY - 6 * u - 18 * u;

    // name and class above the health bar
    K.text(p.name, x0, hpY - 10 * u, K.title(19, hud::TEXT).at(Align::Left, VAlign::Baseline));
    K.text(fmt("%s \xC2\xB7 %s", pc.name, pc.roleName), x0 + total, hpY - 10 * u,
           K.label(12, hud::roleColor(int(pc.role))).at(Align::Right, VAlign::Baseline));
    if (raidRunning(*sim_)) drawRadiationMeter(K, p, x0, hpY - 48 * u, total * 0.4f);
    drawCurse(K, p, x0, hpY - 40 * u);
    // health with damage trail, shield and numbers
    const float k = p.hp / p.maxHp;
    K.bar(x0, hpY, total, 18 * u, k, hud::BarStyle{hud::HP}, hpTrail(p.id, k), p.fx.shield / p.maxHp);
    K.text(fmt("%.0f / %.0f", double(std::max(0.0f, p.hp)), double(p.maxHp)), cx, hpY + 9 * u, K.number(13).at(Align::Center, VAlign::Middle));
    hud::BarStyle aetherBar;
    aetherBar.fill = hud::AETHER, aetherBar.back = packColor(10, 18, 34, 215), aetherBar.radius = 2;
    K.bar(x0, aetherY, total, 10 * u, p.aether / p.maxAether, aetherBar);
    const bool canDodge = p.energy >= DODGE_ENERGY;
    hud::BarStyle eb;
    eb.fill = dodgeDenied_ > 0 ? hud::HOSTILE : canDodge ? hud::ENERGY : hud::mix(hud::ENERGY, hud::FAINT, 0.6f);
    eb.back = dodgeDenied_ > 0 ? packColor(70, 14, 10, 220) : packColor(26, 20, 10, 210);
    eb.radius = 2, eb.segments = int(std::lround(p.maxEnergy / DODGE_ENERGY));
    K.bar(x0, energyY, total, 8 * u, p.energy / p.maxEnergy, eb);
    const bool steamMissing = p.steam < p.maxSteam - 0.5f;
    if (p.alive() && (p.anim.airborne || p.steamBoosting || steamMissing)) {
        float charX = float(w) * 0.5f, charY = float(h) * 0.5f;
        if (!camera_.worldToScreen(p.anim.pos + Vec3{0, 1.25f, 0}, charX, charY)) {
            charX = float(w) * 0.5f;
            charY = float(h) * 0.5f;
        }
        const float arcRadius = 74 * u;
        const float arcCx = std::clamp(charX + 18 * u, 90 * u, float(w) - arcRadius - 32 * u);
        const float arcCy = std::clamp(charY, arcRadius + 30 * u, float(h) - arcRadius - 56 * u);
        const float steamFrac = std::clamp(p.steam / std::max(1.0f, p.maxSteam), 0.0f, 1.0f);
        const float minFrac = STEAM_BOOST_MIN / std::max(1.0f, p.maxSteam);
        const bool replenishing = !p.steamBoosting && !p.anim.airborne && steamMissing;
        K.steamTachometer(arcCx, arcCy, arcRadius, steamFrac, minFrac, p.steamBoosting, replenishing);
    }

    // one action slot: icon, key cap, wait sweep + seconds, stored charges + recharge line, ready / refused glows
    struct Slot {
        HudIcon glyph = HudIcon::Attack;  // used when `painted` is false
        uint32_t tint = hud::TEXT;
        bool painted = false;  // a class skill: its painted icon (game/content/skill_icons.*)
        std::array<float, 4> uv{};
        bool ready = true;
        float wait = 0, span = 0;  // seconds left of what the slot waits for, and its full length
        int count = -1;            // stored charges / dodges (-1 = none shown)
        float refill = -1;         // 0..1 progress of the next charge (-1 = none)
        int cost = 0;
        bool affordable = true;
        float denied = 0, flash = 0;
    };
    auto drawSlot = [&](float x, float sz, const char* key, const Slot& sl) {
        const float y = slotY + (slot - sz);
        const float r = 9 * u;
        if (sl.flash > 0) K.glow(x, y, sz, sz, hud::withAlpha(hud::GOLD, std::min(1.0f, sl.flash * 4)), 18 * u, 9);
        if (sl.denied > 0) K.glow(x, y, sz, sz, hud::withAlpha(hud::HOSTILE, std::min(1.0f, sl.denied * 3)), 16 * u, 9);
        K.b.shape(x, y + 3 * u, sz, sz, ShapeStyle{packColor(0, 0, 0, 160), 0, r + 4 * u, 0, 10 * u});
        const uint32_t edge = sl.denied > 0 ? hud::HOSTILE : sl.flash > 0 ? hud::GOLD : sl.ready ? packColor(150, 120, 78, 230) : packColor(70, 66, 60, 230);
        K.b.shape(x, y, sz, sz, ShapeStyle{packColor(26, 27, 33, 242), edge, r, std::max(1.0f, 1.5f * u), 1, 0.55f});
        if (sl.painted) {
            const float in = 3 * u;
            K.b.draw(*icons_, double(x + sz / 2), double(y + sz / 2), sz - 2 * in, sz - 2 * in, UvRect{sl.uv[0], sl.uv[1], sl.uv[2], sl.uv[3]},
                     sl.ready ? 0xffffffffu : packColor(118, 118, 132));
        } else {
            K.b.shape(x + 3 * u, y + 3 * u, sz - 6 * u, sz - 6 * u, ShapeStyle{hud::withAlpha(sl.tint, sl.ready ? 0.22f : 0.08f), 0, r - 3 * u, 0, 1, 0.25f});
            K.icon(sl.glyph, x + sz / 2, y + sz / 2, sz * 0.64f, sl.ready ? hud::mix(sl.tint, hud::TEXT, 0.5f) : packColor(118, 116, 120));
        }
        if (sl.wait > 0 && sl.span > 0) {  // the sweep: a dark wedge that turns away as the wait runs out
            const float frac = std::clamp(sl.wait / sl.span, 0.0f, 1.0f);
            K.b.shape(x + 2 * u, y + 2 * u, sz - 4 * u, sz - 4 * u, ShapeStyle{packColor(0, 0, 0, 165), 0, r - 2 * u, 0, 1, 1, frac});
            if (sl.count <= 0 || sl.wait >= 0.3f)  // a charge skill's brief lockout between uses stays quiet
                K.text(fmt(sl.wait >= 1 ? "%.0f" : "%.1f", double(sl.wait)), x + sz / 2, y + sz / 2, K.number(sz / u * 0.36f).at(Align::Center, VAlign::Middle));
        }
        if (sl.refill >= 0) {  // regrowth of the next charge along the bottom edge
            K.b.shape(x + 6 * u, y + sz - 6 * u, sz - 12 * u, 3 * u, ShapeStyle{packColor(0, 0, 0, 200), 0, 1.5f * u});
            K.b.shape(x + 6 * u, y + sz - 6 * u, (sz - 12 * u) * sl.refill, 3 * u, ShapeStyle{packColor(120, 200, 255), 0, 1.5f * u});
        }
        if (sl.count >= 0)
            K.text(fmt("%d", sl.count), x + sz - 5 * u, y + sz - (sl.refill >= 0 ? 9 : 5) * u,
                   K.number(14, sl.count > 0 ? hud::GOLD : hud::HOSTILE).at(Align::Right, VAlign::Baseline));
        if (sl.cost > 0) K.text(fmt("%d", sl.cost), x + sz - 5 * u, y + sz - 5 * u, K.number(13, sl.affordable ? hud::AETHER : hud::HOSTILE).at(Align::Right, VAlign::Baseline));
        K.keycap(key, x - 5 * u, y - 7 * u, 18 * u);
    };
    float x = x0;
    Slot attack;
    attack.glyph = HudIcon::Attack, attack.tint = packColor(220, 214, 200);
    drawSlot(x, small, "LMB", attack);
    x += small + side;
    for (int s = 0; s < SKILL_SLOTS; ++s) {
        const size_t i = size_t(s);
        const SkillDef& sk = skillOf(p, s);
        Slot sl;
        sl.painted = true, sl.uv = iconAtlas_.uv(skillIconIndex(p.cls, s));
        sl.ready = skillReady(p, s);
        sl.wait = p.cooldown[i], sl.span = sk.cooldown;
        if (sk.cost > 0) sl.cost = int(sk.cost), sl.affordable = p.aether >= sk.cost;
        sl.denied = skillDenied_[i], sl.flash = skillReadyFlash_[i];
        char key[2] = {char('1' + s), 0};
        drawSlot(x, slot, key, sl);
        evolutionPips(K, sk, x + slot / 2, slotY + slot);
        x += slot + gap;
    }
    x += side - gap;
    Slot dodge;
    dodge.glyph = HudIcon::Dodge, dodge.tint = hud::ENERGY, dodge.ready = canDodge;
    dodge.count = int(p.energy / DODGE_ENERGY), dodge.denied = dodgeDenied_;
    drawSlot(x, small, "V", dodge);
}

void Game::ensureSkillIcons(float s) {
    if (icons_ && iconScale_ == int(s * 4)) return;  // only on the first frame and after a HUD scale change
    iconAtlas_ = buildSkillIcons(std::clamp(int(std::lround(30 * s)), 32, 192));
    icons_ = std::make_unique<Texture>(iconAtlas_.width(), iconAtlas_.height(), TexFormat::RGBA8, TexFilter::Linear, iconAtlas_.rgba.data());
    iconAtlas_.rgba = {};
    iconScale_ = int(s * 4);
}

// ---- world-space overlays: enemy nameplates, the focus target frame (top), floating combat text
namespace {
constexpr float FOCUS_ASSIST_RANGE = 24.0f;  // the target frame shows what the aim assist would hit this far out
}  // namespace

void Game::drawCrosshair(const hud::Kit& K, int w, int h) {
    if (showcase_ >= 0 || heroMenu_.isOpen() || !sim_->player().alive()) return;
    const float u = K.u, cx = float(w) / 2, cy = float(h) / 2;
    const Actor& p = sim_->player();
    const Vec2 aim{-std::sin(camYaw_), -std::cos(camYaw_)};
    const bool onTarget = lockTarget_ != 0 || sim_->aimAssist(p, aim, FOCUS_ASSIST_RANGE, false) != nullptr;
    const uint32_t colour = onTarget ? hud::HOSTILE : packColor(236, 230, 214, 220);
    const uint32_t shadow = packColor(0, 0, 0, 150);
    const float gap = (lockTarget_ ? 5.0f : 8.0f) * u, len = 7 * u, thick = std::max(1.5f, 2 * u);
    for (const auto& [dx, dy] : {std::pair{1.0f, 0.0f}, std::pair{-1.0f, 0.0f}, std::pair{0.0f, 1.0f}, std::pair{0.0f, -1.0f}}) {
        const float bw = dx != 0 ? len : thick, bh = dx != 0 ? thick : len;
        const float x = cx + dx * (gap + len / 2) - bw / 2, y = cy + dy * (gap + len / 2) - bh / 2;
        K.b.shape(x - 1, y - 1, bw + 2, bh + 2, mm::ShapeStyle{shadow, 0, thick});
        K.b.shape(x, y, bw, bh, mm::ShapeStyle{colour, 0, thick / 2});
    }
    K.b.shape(cx - thick, cy - thick, 2 * thick, 2 * thick, mm::ShapeStyle{colour, shadow, thick, 1});
    const Actor* locked = lockTarget_ ? sim_->find(lockTarget_) : nullptr;
    float sx, sy;
    if (!locked || !camera_.worldToScreen(locked->anim.pos + Vec3{0, 1.1f * locked->anim.scale, 0}, sx, sy)) return;
    const float r = 26 * u;  // four gold corners around the locked enemy
    for (const auto& [dx, dy] : {std::pair{1.0f, 1.0f}, std::pair{-1.0f, 1.0f}, std::pair{1.0f, -1.0f}, std::pair{-1.0f, -1.0f}})
        K.diamond(sx + dx * r, sy + dy * r, 10 * u, hud::GOLD, shadow);
}

void Game::drawTargetHud(const hud::Kit& K, int w, int /*h*/) {
    const float u = K.u;
    const Actor& p = sim_->player();
    const Actor* focus = lockTarget_ ? sim_->find(lockTarget_) : nullptr;
    if (!focus) focus = sim_->aimAssist(p, {-std::sin(camYaw_), -std::cos(camYaw_)}, FOCUS_ASSIST_RANGE, false);
    const InstanceRun& run = sim_->run();
    for (const Actor& a : sim_->actors()) {
        if (a.faction == Faction::Player || !a.alive() || a.enemy.active() || a.colossal != NOT_COLOSSAL) continue;
        const float dist = length(a.anim.pos - p.anim.pos);
        float sx, sy;
        if (dist >= 22 || !camera_.worldToScreen(a.anim.pos + Vec3{0, 2.1f, 0}, sx, sy)) continue;
        const float k = a.hp / a.maxHp;
        const bool isFocus = &a == focus;
        if (k >= 1 && !isFocus) continue;
        if (run.active && a.id == run.bossId) continue;  // the boss has its own bar
        const float bw = (isFocus ? 84 : 66) * u, bh = (isFocus ? 7 : 5) * u;
        hud::BarStyle st{hud::HP};
        st.radius = 2;
        K.bar(sx - bw / 2, sy, bw, bh, k, st, hpTrail(a.id, k));
        if (isFocus) {
            K.text(a.name, sx, sy - 7 * u, K.label(13, hud::TEXT).at(Align::Center, VAlign::Baseline));
            K.diamond(sx - bw / 2 - 8 * u, sy + bh / 2, 9 * u, hud::HOSTILE, packColor(0, 0, 0, 200));
        }
    }
    drawEventMarkers(K);
    drawEnemyPlates(K, focus);
    if (focus && !(run.active && run.bossEngaged && !run.bossDead) && !colossusHudShown()) {
        const float bw = 380 * u, cx = float(w) / 2, y = 54 * u;
        K.text(focus->name, cx, y - 12 * u, K.title(21, hud::TEXT).at(Align::Center, VAlign::Baseline));
        const float k = focus->hp / focus->maxHp;
        K.bar(cx - bw / 2, y, bw, 12 * u, k, hud::BarStyle{hud::HP}, hpTrail(focus->id, k));
        K.text(fmt("%.0f %%", double(std::max(0.0f, k) * 100)), cx + bw / 2 - 6 * u, y + 6 * u, K.number(11).at(Align::Right, VAlign::Middle));
        for (const float side : {-1.0f, 1.0f}) K.diamond(cx + side * (bw / 2 + 12 * u), y + 6 * u, 11 * u, hud::GOLD_DEEP, packColor(0, 0, 0, 200));
    }
    drawFloatingTexts(K);
}

void Game::drawFloatingTexts(const hud::Kit& K) {
    const float u = K.u;
    for (const FloatText& t : texts_) {
        float sx, sy;
        if (!camera_.worldToScreen(t.pos, sx, sy)) continue;
        const float a = std::clamp(1.4f - t.age * 1.2f, 0.0f, 1.0f);
        const float pop = 1 + 0.55f * std::exp(-t.age * 14);
        sx += t.drift * 34 * u * std::sqrt(t.age);
        TextStyle st;
        switch (t.kind) {
            case FloatText::Big: st = K.number(30 * pop, t.color); break;
            case FloatText::Damage: st = K.number(21 * pop, t.color); break;
            case FloatText::Heal: st = K.number(20 * pop, t.color); break;
            case FloatText::Absorb: st = K.number(17, t.color); break;
            case FloatText::SkillName: st = K.label(14, t.color).outlined(hud::INK, std::max(1.0f, 1.3f * u)); break;
        }
        st.color = hud::withAlpha(st.color, a), st.outline = hud::withAlpha(st.outline, a), st.shadow = hud::withAlpha(st.shadow, a);
        K.text(t.text, sx, sy, st.at(Align::Center, VAlign::Middle));
    }
}

// ---- dungeon: waypoint and prompts outside; tracker, boss bar, banners inside
void Game::drawInstanceHud(const hud::Kit& K, int w, int h) {
    const float u = K.u;
    const InstanceRun& run = sim_->run();
    const Actor& p = sim_->player();
    const float cx = float(w) / 2;
    auto prompt = [&](const char* key, const std::string& text) {  // "[E] text" centred below the character
        const TextStyle st = K.label(16, hud::TEXT);
        const float kh = 26 * u, tw = K.measure(text, st), kw = K.keycapWidth(key, kh);
        const float pw = kw + 12 * u + tw + 36 * u, ph = 44 * u, px = cx - pw / 2, py = float(h) * 0.64f;
        K.pill(px, py, pw, ph);
        K.keycap(key, px + 18 * u, py + (ph - kh) / 2, kh, hud::GOLD);
        K.text(text, px + 18 * u + kw + 12 * u, py + ph / 2, TextStyle(st).at(Align::Left, VAlign::Middle));
    };

    if (!run.active) {
        if (!travel_.active())
            if (const int lift = sim_->nearElevator(); lift >= 0) {
                const ElevatorSite& site = map_.elevators[size_t(lift)];
                prompt("E", fmt("%s nach %s", transitVehicleName(site.mode), site.label.c_str()));
                return;
            }
        if (!travel_.active())
            if (const int door = doors_.nearestDoor(p.anim.pos); door >= 0) {
                prompt("E", doors_.doors()[size_t(door)].open ? "Tuer schliessen" : "Tuer oeffnen");
                return;
            }
        if (hasDungeon_) {
            const Vec3 portal{dungeon_.portal.x, dungeon_.portalY + 6.5f, dungeon_.portal.y};
            const float dist = length(Vec2{portal.x - p.anim.pos.x, portal.z - p.anim.pos.z});
            float sx, sy;
            if (dist > 6 && camera_.worldToScreen(portal, sx, sy)) {
                K.glow(sx - 6 * u, sy - 6 * u, 12 * u, 12 * u, hud::withAlpha(hud::GOLD, 0.5f), 16 * u, 6);
                K.diamond(sx, sy, 14 * u, hud::GOLD, packColor(40, 26, 10, 230));
                K.text(dungeon_.name, sx, sy - 16 * u, K.label(13, hud::TEXT).at(Align::Center, VAlign::Baseline));
                K.text(fmt("%.0f m", double(dist)), sx, sy + 20 * u, K.body(12, hud::DIM).at(Align::Center, VAlign::Middle));
            } else if (dist > 6) {
                K.text(fmt("%s \xC2\xB7 %.0f m hinter dir", dungeon_.name.c_str(), double(dist)), cx, 100 * u, K.body(14, hud::DIM).at(Align::Center));
            }
            if (sim_->nearPortal()) prompt("E", fmt("Lift in die Tiefe \xC2\xB7 %s \xC2\xB7 Schluesselstufe +%d", dungeon_.name.c_str(), run.keyLevel));
        }
        return;
    }

    // ---- tracker (right, below the map and the zone label)
    {
        const float tw = 262 * u, tx = float(w) - tw - 24 * u;
        const float ty = minimapLayout(hudScale(), w).bottom + 50 * u;
        const bool raid = raidRunning(*sim_);
        const float pad = 14 * u, th = (raid ? 196 : 172) * u;
        K.panel(tx, ty, tw, th, hud::GOLD);
        float y = ty + pad;
        const std::string badge = fmt("+%d", run.keyLevel - run.keyChange);
        const TextStyle bs = K.label(13, hud::GOLD);
        const float bw = K.measure(badge, bs) + 16 * u;
        K.pill(tx + tw - pad - bw, y - 2 * u, bw, 22 * u);
        K.text(badge, tx + tw - pad - bw / 2, y + 9 * u, TextStyle(bs).at(Align::Center, VAlign::Middle));
        K.text(dungeon_.name, tx + pad, y, K.font.fit(dungeon_.name, K.title(16, hud::GOLD), tw - 2 * pad - bw - 8 * u, 10 * u));
        y += 30 * u;
        const bool late = run.elapsed > run.timeLimit;
        const float clockW = K.text(clockText(run.elapsed), tx + pad, y, K.number(24, late ? hud::HOSTILE : hud::TEXT));
        K.text("/ " + clockText(run.timeLimit), tx + pad + clockW + 6 * u, y + K.font.capHeight(K.number(24)), K.body(14, hud::DIM).at(Align::Left, VAlign::Baseline));
        K.icon(HudIcon::Skull, tx + tw - pad - 30 * u, y + 9 * u, 16 * u, hud::DIM);
        K.text(fmt("%d", run.deaths), tx + tw - pad, y + 9 * u, K.label(14, run.deaths ? hud::HOSTILE : hud::DIM).at(Align::Right, VAlign::Middle));
        y += 30 * u;
        hud::BarStyle tb{late ? hud::HOSTILE : packColor(226, 214, 190)};
        tb.radius = 2;
        K.bar(tx + pad, y, tw - 2 * pad, 4 * u, run.elapsed / run.timeLimit, tb);
        y += 18 * u;
        auto objective = [&](bool done, const std::string& text, float yy) {
            K.diamond(tx + pad + 6 * u, yy + 7 * u, 11 * u, done ? hud::GOOD : packColor(30, 30, 34, 230), done ? 0u : hud::DIM);
            K.text(text, tx + pad + 20 * u, yy, K.font.fit(text, K.body(14, done ? hud::GOOD : hud::TEXT), tw - 2 * pad - 20 * u, 10 * u));
        };
        const float trash = std::min(1.0f, float(run.trash) / float(std::max(1, run.trashRequired)));
        objective(trash >= 1, fmt("Feinde besiegt  %.0f %%", double(trash) * 100.0), y);
        hud::BarStyle ob{packColor(214, 160, 76)};
        ob.radius = 1.5f, ob.frame = false;
        K.bar(tx + pad + 20 * u, y + 22 * u, tw - 2 * pad - 20 * u, 3 * u, trash, ob);
        y += 36 * u;
        if (raid) drawEncounterObjective(K, *sim_, tx + pad, y, tw - 2 * pad);
        else objective(run.bossDead, run.bossDead ? "Druckmeisterin besiegt" : run.sealed ? "Dampfschott verschlossen" : "Dampfschott offen \xC2\xB7 Kesselhalle", y);
        if (raid) minimap_->drawArena(K, *sim_, tx, ty + th + 12 * u, tw, 200 * u);
    }

    // ---- boss bar (top centre): name, epithet, phase notch at 50 %
    if (run.bossEngaged && !run.bossDead)
        for (const Actor& a : sim_->actors()) {
            if (a.id != run.bossId) continue;
            const float bw = std::min(620 * u, float(w) * 0.5f), y = 72 * u;
            if (raidRunning(*sim_)) drawEncounterLabel(K, *sim_, cx, y - 52 * u);
            const size_t comma = a.name.find(", ");
            const std::string name = a.name.substr(0, comma), epithet = comma == std::string::npos ? std::string() : a.name.substr(comma + 2);
            K.text(name, cx, y - 26 * u, K.title(28, packColor(255, 204, 140)).at(Align::Center, VAlign::Baseline));
            if (!epithet.empty()) K.text(epithet, cx, y - 9 * u, K.label(11, hud::DIM).at(Align::Center, VAlign::Baseline));
            const float k = a.hp / a.maxHp;
            hud::BarStyle bs{hud::BOSS};
            bs.segments = 2;
            K.bar(cx - bw / 2, y, bw, 16 * u, k, bs, hpTrail(a.id, k));
            K.diamond(cx, y + 8 * u, 12 * u, a.phase == 2 ? hud::GOLD : packColor(60, 50, 40, 240), packColor(0, 0, 0, 220));
            K.text(fmt("%.0f %%", double(std::max(0.0f, k) * 100)), cx + bw / 2 - 8 * u, y + 8 * u, K.number(12).at(Align::Right, VAlign::Middle));
            for (const float side : {-1.0f, 1.0f}) K.diamond(cx + side * (bw / 2 + 14 * u), y + 8 * u, 13 * u, hud::GOLD_DEEP, packColor(0, 0, 0, 200));
            if (a.phase == 2) {
                const TextStyle ps = K.label(12, hud::GOLD);
                const float pw = K.measure("PHASE 2", ps) + 20 * u;
                K.pill(cx - pw / 2, y + 26 * u, pw, 22 * u);
                K.text("PHASE 2", cx, y + 37 * u, TextStyle(ps).at(Align::Center, VAlign::Middle));
            }
        }

    // ---- banners and prompts
    drawRaidBanner(K, *sim_, w, h);
    drawRaidPrompts(K, *sim_, w, h);
    if (run.wipeTimer >= 0) {
        K.band(float(h) * 0.4f - 46 * u, 92 * u, float(w), 1);
        K.text("Gruppe besiegt", cx, float(h) * 0.4f, K.title(52, hud::HOSTILE).at(Align::Center, VAlign::Middle));
    }
    if (run.completed) {
        const float y = float(h) * 0.24f;
        const uint32_t c = run.inTime ? hud::GOLD : packColor(226, 130, 96);
        K.band(y - 52 * u, 130 * u, float(w), 1);
        K.text("Abgeschlossen", cx, y, K.title(46, c).at(Align::Center, VAlign::Middle));
        K.ornament(cx, y + 34 * u, 460 * u, hud::withAlpha(c, 0.8f));
        const std::string res = fmt("Zeit %s \xC2\xB7 %s", clockText(run.elapsed).c_str(),
                                    run.inTime ? fmt("Schluessel +%d", run.keyChange).c_str() : "Zeit ueberschritten");
        K.text(res, cx, y + 54 * u, K.label(16, hud::TEXT).at(Align::Center, VAlign::Middle));
        if (!run.loot.empty()) K.text("Beute: " + run.loot, cx, y + 80 * u, K.body(15, hud::GOLD).at(Align::Center, VAlign::Middle));
    }
    if (sim_->nearChest()) prompt("E", run.chestOpened ? "Lift nach oben" : "Lohnkiste oeffnen");
}

// ---- party frames (left) and the group panel (P)
void Game::drawPartyHud(const hud::Kit& K, int w, int h) {
    const float u = K.u;
    const Party& party = sim_->party();
    const Actor& p = sim_->player();

    const float cw = 228 * u, ch = 46 * u, x = 24 * u;
    float y = float(h) * 0.30f;
    const bool raid = raidRunning(*sim_);
    if (raid) drawRaidFrames(K, *sim_, x, float(h) * 0.22f);
    for (int i = 0; i < PARTY_SIZE && !raid; ++i) {
        const PartySlot& ps = party.slots[size_t(i)];
        if (ps.kind == PartySlot::Kind::Empty) continue;
        const Actor* a = sim_->find(ps.actorId);
        if (!a) continue;
        const ClassDef& cd = classDef(a->cls);
        const bool alive = a->alive();
        const uint32_t rc = hud::roleColor(int(cd.role));
        K.panel(x, y, cw, ch, a->id == p.id ? hud::GOLD : 0u, 0.9f);
        K.b.shape(x, y, 3 * u, ch, ShapeStyle{alive ? rc : hud::FAINT, 0, 1.5f * u});
        K.icon(alive ? hud::roleIcon(int(cd.role)) : HudIcon::Skull, x + 22 * u, y + ch / 2, 22 * u, alive ? rc : hud::FAINT);
        K.text(a->name, x + 40 * u, y + 9 * u, K.label(14, alive ? hud::TEXT : hud::FAINT));
        K.text(ps.kind == PartySlot::Kind::Bot ? fmt("%s \xC2\xB7 Bot", cd.name) : std::string(cd.name), x + cw - 10 * u, y + 10 * u,
               K.body(12, hud::DIM).at(Align::Right));
        const float k = alive ? a->hp / a->maxHp : 0;
        hud::BarStyle bs{alive ? hud::HP_FRIEND : packColor(70, 70, 70)};
        bs.radius = 2;
        K.bar(x + 40 * u, y + 30 * u, cw - 52 * u, 7 * u, k, bs, hpTrail(a->id, k), a->fx.shield / a->maxHp);
        y += ch + 7 * u;
    }

    if (!partyPanel_) return;
    // ---- group panel
    const float pw = std::min(640 * u, float(w) * 0.9f), pad = 22 * u;
    const float rowH = 32 * u, kitH = 36 * u;
    const float ph = pad + 50 * u + PARTY_SIZE * rowH + 24 * u + SKILL_SLOTS * kitH + 50 * u;
    const float px = float(w) / 2 - pw / 2, py = std::max(16 * u, std::min(float(h) * 0.5f - ph / 2, float(h) - 178 * u - ph));  // above the skill bar
    K.panel(px, py, pw, ph, hud::GOLD);
    K.text(fmt("Gruppe %d / %d", party.members(), PARTY_SIZE), px + pad, py + pad, K.title(22, hud::GOLD));
    if (sim_->run().active)
        K.text(fmt("Gegnerstaerke x%.2f", double(sim_->run().scale)), px + pw - pad, py + pad + 4 * u, K.body(14, hud::DIM).at(Align::Right));
    float yy = py + pad + 44 * u;
    K.ornament(px + pw / 2, yy - 8 * u, pw - 2 * pad, hud::withAlpha(hud::GOLD_DEEP, 0.9f));
    for (int i = 0; i < PARTY_SIZE; ++i) {
        const PartySlot& ps = party.slots[size_t(i)];
        const float my = yy + rowH / 2;
        K.text(fmt("%d", i + 1), px + pad, my, K.label(14, hud::FAINT).at(Align::Left, VAlign::Middle));
        if (ps.kind == PartySlot::Kind::Empty) {
            K.text("Freier Platz", px + pad + 30 * u, my, K.body(14, hud::FAINT).at(Align::Left, VAlign::Middle));
        } else {
            const ClassDef& cd = classDef(ps.cls);
            const Actor* a = sim_->find(ps.actorId);
            K.icon(hud::roleIcon(int(cd.role)), px + pad + 40 * u, my, 20 * u, hud::roleColor(int(cd.role)));
            K.text(a ? a->name : std::string("?"), px + pad + 58 * u, my, K.label(15, hud::TEXT).at(Align::Left, VAlign::Middle));
            K.text(fmt("%s \xC2\xB7 %s", cd.name, cd.roleName), px + pad + 220 * u, my, K.body(14, hud::DIM).at(Align::Left, VAlign::Middle));
            const bool bot = ps.kind == PartySlot::Kind::Bot;
            K.text(bot ? "BOT" : "SPIELER", px + pw - pad, my, K.label(12, bot ? hud::DIM : hud::GOLD).at(Align::Right, VAlign::Middle));
        }
        yy += rowH;
    }
    yy += 12 * u;
    K.text("Deine Faehigkeiten", px + pad, yy, K.label(12, hud::GOLD));
    yy += 22 * u;
    for (int k = 0; k < SKILL_SLOTS; ++k) {  // your kit
        const SkillDef& sk = skillOf(p, k);
        const float ic = 28 * u;
        const std::array<float, 4> iuv = iconAtlas_.uv(skillIconIndex(p.cls, k));
        K.b.draw(*icons_, double(px + pad + ic / 2), double(yy + ic / 2), ic, ic, UvRect{iuv[0], iuv[1], iuv[2], iuv[3]});
        K.text(fmt("%d  %s", k + 1, sk.name), px + pad + ic + 12 * u, yy + 1 * u, K.label(13, hud::TEXT));
        K.text(sk.cost > 0 ? fmt("%.0f Aether \xC2\xB7 %g s", double(sk.cost), double(sk.cooldown)) : fmt("%g s", double(sk.cooldown)), px + pw - pad, yy + 1 * u, K.body(13, hud::DIM).at(Align::Right));
        K.text(sk.hint, px + pad + ic + 12 * u, yy + 17 * u, K.font.fit(sk.hint, K.body(13, hud::DIM), pw - 2 * pad - ic - 12 * u, 9 * u));
        yy += kitH;
    }
    // footer: key caps
    const float kh = 22 * u, fy = py + ph - pad - kh + 4 * u;
    const std::pair<const char*, const char*> keys[] = {{"F", "Mit Bots auffuellen"}, {"X", "Bot entfernen"}, {"P", "Schliessen"}};
    const TextStyle fs = K.body(14, hud::TEXT);
    float fw = 0;
    for (const auto& [key, text] : keys) fw += K.keycapWidth(key, kh) + 8 * u + K.measure(text, fs) + 22 * u;
    float fx = px + pw / 2 - (fw - 22 * u) / 2;
    for (const auto& [key, text] : keys) {
        fx += K.keycap(key, fx, fy, kh) + 8 * u;
        fx += K.text(text, fx, fy + kh / 2, TextStyle(fs).at(Align::Left, VAlign::Middle)) + 22 * u;
    }
}

void Game::drawProfiler(const hud::Kit& K) {
    const float u = K.u;
    struct Row {
        std::string label, value;
    };
    std::vector<Row> rows;
    const RenderStats& st = renderer_->stats();
    rows.push_back({fmt("%.0f FPS \xC2\xB7 %d Draw Calls \xC2\xB7 %d Dispatches \xC2\xB7 %.2f Mio. Dreiecke", fpsSmooth_, gpuStats.drawCalls,
                        gpuStats.dispatches, double(gpuStats.triangles) / 1e6), ""});
    rows.push_back({fmt("Terrain %zu Knoten \xC2\xB7 Vegetation %zu Instanzen / %zu Zellen \xC2\xB7 %zu dynamisch", st.terrainNodes,
                        st.vegetationInstances, st.vegetationCells, st.dynamicInstances), ""});
    if (st.gaslight.visible > 0)  // cap hits drop the farthest lights
        rows.push_back({fmt("Gaslicht %d sichtbar \xC2\xB7 %d verworfen \xC2\xB7 %d Cluster voll", st.gaslight.visible, st.gaslight.dropped,
                            st.gaslight.clusterOverflows), ""});
    rows.push_back({"GPU gesamt", fmt("%.2f ms", renderer_->gpuTimers().totalMs())});
    for (const auto& r : renderer_->gpuTimers().results()) rows.push_back({"GPU  " + r.first, fmt("%.2f ms", r.second)});
    for (const auto& c : renderer_->cpuProfiler().sections()) rows.push_back({"CPU  " + c.name, fmt("%.2f ms", c.smoothMs)});
    if (crowd_) {  // NPC
        rows.push_back({"CPU  NPC-Sim", fmt("%.2f ms", crowd_->simMs())});
        rows.push_back({"CPU  NPC-Animation", fmt("%.2f ms", crowd_->drawMs())});
    }
    const TextStyle ts = K.body(13, packColor(222, 230, 222));
    float lw = 0, vw = 0, wide = 0;
    for (const Row& r : rows) {
        if (r.value.empty()) wide = std::max(wide, K.measure(r.label, ts));
        else lw = std::max(lw, K.measure(r.label, ts)), vw = std::max(vw, K.measure(r.value, ts));
    }
    const float pad = 12 * u, line = 19 * u, pw = std::max(wide, lw + 24 * u + vw) + 2 * pad;
    K.panel(16 * u, 16 * u, pw, float(rows.size()) * line + 2 * pad - 6 * u, 0, 0.95f);
    float y = 16 * u + pad;
    for (const Row& r : rows) {
        K.text(r.label, 16 * u + pad, y, ts);
        if (!r.value.empty()) K.text(r.value, 16 * u + pw - pad, y, TextStyle(ts).tint(hud::GOLD).at(Align::Right));
        y += line;
    }
}

// ---- MENU: pause menu (Escape). State machine: game/ui/pause_menu.*; key table: game/ui/controls.*
Game::MenuLayout Game::menuLayout(int w, int h) const {
    MenuLayout L;
    const hud::Kit K = hudKit();
    const float u = K.u;
    L.s = hudScale();
    L.ts = 1;
    const float pad = 26 * u, title = 76 * u, gap = 10 * u, entryH = 48 * u, backH = 44 * u;
    float pw = 400 * u, ph = 0;
    const int n = menu_.entries();
    switch (menu_.page()) {
        case MenuPage::Main: ph = pad + title + float(n) * (entryH + gap) - gap + pad; break;
        case MenuPage::SwapClass: pw = 500 * u, ph = pad + title + float(int(ClassId::Count)) * (60 * u + gap) + entryH + gap + 8 * u + backH + pad; break;
        case MenuPage::Controls:
            for (const float f : {1.0f, 0.85f, 0.72f, 0.6f}) {  // smaller text when the window is too small
                float kw = 0, aw = 0;
                const TextStyle as = K.body(CTRL_TEXT * f), hs = K.label(13 * f);
                for (const ControlBinding& b : controlBindings()) {
                    if (!b.keyLabel) continue;
                    kw = std::max(kw, K.keycapWidth(b.keyLabel, CTRL_KEY * f * u));
                    aw = std::max(aw, K.measure(b.action, as));
                }
                for (int g = 0; g < int(ControlGroup::Count); ++g) aw = std::max(aw, K.measure(controlGroupName(ControlGroup(g)), hs) - kw);
                L.ts = f, L.keyW = kw, L.colW = kw + 14 * f * u + aw;
                int g0 = 0, g1 = 0;
                const int l0 = controlsLines(0, g0), l1 = controlsLines(1, g1);
                const float colH = std::max(float(l0) * CTRL_LINE + float(g0) * CTRL_HEAD, float(l1) * CTRL_LINE + float(g1) * CTRL_HEAD) * f * u;
                pw = std::max(2 * L.colW + 3 * pad, 420 * u);
                ph = pad + title + colH + 12 * u + backH + pad;
                if (pw <= float(w) * 0.96f && ph <= float(h) * 0.92f) break;
            }
            break;
        case MenuPage::Closed: return L;
    }
    L.panel = {std::floor((float(w) - pw) / 2), std::floor((float(h) - ph) / 2), pw, ph};
    const MenuBox& P = L.panel;
    float y = P.y + pad + title;
    for (int i = 0; i < n && i < int(L.entry.size()); ++i) {
        if (i == menu_.backEntry()) {
            const float bw = std::min(P.w - 2 * pad, 200 * u);
            L.entry[size_t(i)] = {P.x + P.w / 2 - bw / 2, P.y + P.h - pad - backH, bw, backH};
            continue;
        }
        const float eh = menu_.page() == MenuPage::SwapClass && i < PauseMenu::SEX_ENTRY ? 60 * u : entryH;
        L.entry[size_t(i)] = {P.x + pad, y, P.w - 2 * pad, eh};
        y += eh + gap;
    }
    return L;
}

void Game::drawPauseMenu(int w, int h) {
    const MenuLayout L = menuLayout(w, h);
    const hud::Kit K = hudKit();
    const float u = K.u;
    const MenuBox& P = L.panel;
    const float pad = 26 * u, cx = P.x + P.w / 2;

    K.b.rect(0, 0, float(w), float(h), packColor(4, 5, 8, 150));  // dim the world, darker around the panel
    K.b.shape(P.x - 120 * u, P.y - 120 * u, P.w + 240 * u, P.h + 240 * u, ShapeStyle{packColor(0, 0, 0, 120), 0, 120 * u, 0, 200 * u});
    K.panel(P.x, P.y, P.w, P.h, hud::GOLD);
    K.text(menuTitle(menu_.page()), cx, P.y + pad + 22 * u, K.font.fit(menuTitle(menu_.page()), K.title(34, hud::GOLD), P.w - 2 * pad, 16 * u)
                                                                 .at(Align::Center, VAlign::Middle));
    K.ornament(cx, P.y + pad + 54 * u, P.w - 2 * pad, hud::withAlpha(hud::GOLD_DEEP, 0.9f));

    auto button = [&](const MenuBox& b, bool sel) {
        if (sel) K.glow(b.x, b.y, b.w, b.h, hud::withAlpha(hud::GOLD, 0.22f), 16 * u, 6);
        K.b.shape(b.x, b.y, b.w, b.h,
                  ShapeStyle{sel ? packColor(84, 62, 32, 240) : packColor(30, 31, 36, 210), sel ? hud::GOLD_DEEP : packColor(255, 255, 255, 22), 6 * u,
                             std::max(1.0f, u), 1, sel ? 0.55f : 0.8f});
        if (sel) K.b.shape(b.x + 1 * u, b.y + 6 * u, 3 * u, b.h - 12 * u, ShapeStyle{hud::GOLD, 0, 1.5f * u});
    };
    const int cursor = menu_.cursor();
    switch (menu_.page()) {
        case MenuPage::Main:
            for (int i = 0; i < int(MenuEntry::Count); ++i) {
                const MenuBox& b = L.entry[size_t(i)];
                button(b, i == cursor);
                TextStyle st = K.label(16, i == cursor ? hud::GOLD : hud::TEXT);
                st.tracking = 0.12f;
                K.text(PauseMenu::entryLabel(MenuEntry(i)), b.x + b.w / 2, b.y + b.h / 2, st.at(Align::Center, VAlign::Middle));
            }
            break;
        case MenuPage::SwapClass: {
            const ClassId current = sim_->player().cls;
            for (int i = 0; i < int(ClassId::Count); ++i) {
                const MenuBox& b = L.entry[size_t(i)];
                const ClassDef& cd = classDef(ClassId(i));
                const bool sel = i == cursor;
                button(b, sel);
                const uint32_t rc = hud::roleColor(int(cd.role));
                K.b.shape(b.x + 12 * u, b.y + 10 * u, b.h - 20 * u, b.h - 20 * u, ShapeStyle{hud::withAlpha(rc, 0.18f), hud::withAlpha(rc, 0.7f), 6 * u, std::max(1.0f, u)});
                K.icon(hud::roleIcon(int(cd.role)), b.x + 12 * u + (b.h - 20 * u) / 2, b.y + b.h / 2, (b.h - 20 * u) * 0.7f, rc);
                K.text(fmt("%s \xC2\xB7 %s", cd.name, cd.roleName), b.x + b.h + 4 * u, b.y + 12 * u, K.label(16, sel ? hud::GOLD : hud::TEXT));
                K.text(PauseMenu::classWeapon(ClassId(i)), b.x + b.h + 4 * u, b.y + 36 * u, K.body(13, hud::DIM));
                if (ClassId(i) == current) {
                    const TextStyle as = K.label(11, hud::GOLD);
                    const float aw = K.measure("AKTIV", as) + 18 * u;
                    K.pill(b.x + b.w - 14 * u - aw, b.y + b.h / 2 - 11 * u, aw, 22 * u);
                    K.text("AKTIV", b.x + b.w - 14 * u - aw / 2, b.y + b.h / 2, TextStyle(as).at(Align::Center, VAlign::Middle));
                }
            }
            const MenuBox& b = L.entry[size_t(PauseMenu::SEX_ENTRY)];
            const bool sel = cursor == PauseMenu::SEX_ENTRY;
            button(b, sel);
            TextStyle st = K.label(15, sel ? hud::GOLD : hud::TEXT);
            st.tracking = 0.1f;
            K.text(fmt("FIGUR: %s", menu_.sex() == Sex::Male ? "MAENNLICH" : "WEIBLICH"), b.x + b.w / 2, b.y + b.h / 2, st.at(Align::Center, VAlign::Middle));
            break;
        }
        case MenuPage::Controls: {
            const float f = L.ts;
            const TextStyle hs = K.label(13 * f, hud::GOLD), as = K.body(CTRL_TEXT * f, hud::TEXT);
            for (int col = 0; col < 2; ++col) {
                const float x = P.x + pad + float(col) * (L.colW + pad);
                float y = P.y + pad + 76 * u;
                for (int g = 0; g < int(ControlGroup::Count); ++g) {
                    if (controlsColumn(ControlGroup(g)) != col) continue;
                    K.text(controlGroupName(ControlGroup(g)), x, y + 6 * f * u, hs);
                    K.b.rect(x, y + 24 * f * u, L.colW, std::max(1.0f, u), hud::withAlpha(hud::GOLD_DEEP, 0.7f));
                    y += CTRL_HEAD * f * u;
                    for (const ControlBinding& b : controlBindings()) {
                        if (b.group != ControlGroup(g) || !b.keyLabel) continue;
                        const float kh = CTRL_KEY * f * u;
                        K.keycap(b.keyLabel, x + L.keyW - K.keycapWidth(b.keyLabel, kh), y, kh);
                        K.text(b.action, x + L.keyW + 14 * f * u, y + kh / 2, TextStyle(as).at(Align::Left, VAlign::Middle));
                        y += CTRL_LINE * f * u;
                    }
                }
            }
            break;
        }
        case MenuPage::Closed: break;
    }
    if (const int back = menu_.backEntry(); back >= 0) {
        const MenuBox& b = L.entry[size_t(back)];
        button(b, cursor == back);
        TextStyle st = K.label(15, cursor == back ? hud::GOLD : hud::TEXT);
        st.tracking = 0.12f;
        K.text("ZURUECK", b.x + b.w / 2, b.y + b.h / 2, st.at(Align::Center, VAlign::Middle));
    }
    // key help under the panel (labels from the controls table)
    const float kh = 22 * u, fy = std::min(float(h) - kh - 8 * u, P.y + P.h + 16 * u);
    const std::pair<const char*, const char*> keys[] = {{controlBinding(Control::MenuUp).keyLabel, "Waehlen"},
                                                        {controlBinding(Control::MenuConfirm).keyLabel, "Bestaetigen"},
                                                        {controlBinding(Control::Menu).keyLabel, menu_.page() == MenuPage::Main ? "Schliessen" : "Zurueck"}};
    const TextStyle fs = K.body(14, hud::TEXT);
    float fw = 0;
    for (const auto& [key, text] : keys) fw += K.keycapWidth(key, kh) + 8 * u + K.measure(text, fs) + 24 * u;
    float fx = cx - (fw - 24 * u) / 2;
    for (const auto& [key, text] : keys) {
        fx += K.keycap(key, fx, fy, kh) + 8 * u;
        fx += K.text(text, fx, fy + kh / 2, TextStyle(fs).at(Align::Left, VAlign::Middle)) + 24 * u;
    }
}
// ---- /MENU

}  // namespace game
