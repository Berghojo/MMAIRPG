// Pause menu (Escape): state machine, the controls table, and the class swap it triggers in the sim.
#include <memory>
#include <set>
#include <string>

#include "engine/terrain/heightfield.hpp"
#include "game/sim/party.hpp"
#include "game/sim/world_sim.hpp"
#include "game/ui/controls.hpp"
#include "game/ui/pause_menu.hpp"
#include "tests/test.hpp"

using namespace mm;
using game::ClassId;
using game::MenuCommand;
using game::MenuKey;
using game::MenuPage;

TEST("Menue: Esc oeffnet und schliesst, Pfeile laufen im Kreis") {
    game::PauseMenu m;
    CHECK(!m.open());
    CHECK_EQ(m.entries(), 0);
    m.press(MenuKey::Down, ClassId::Klinge);  // closed: navigation does nothing
    m.press(MenuKey::Confirm, ClassId::Klinge);
    CHECK(!m.open());
    m.press(MenuKey::Escape, ClassId::Klinge);
    CHECK(m.page() == MenuPage::Main);
    CHECK_EQ(m.cursor(), 0);
    CHECK_EQ(m.entries(), int(game::MenuEntry::Count));
    m.press(MenuKey::Up, ClassId::Klinge);  // wraps to the last entry
    CHECK_EQ(m.cursor(), int(game::MenuEntry::Quit));
    m.press(MenuKey::Down, ClassId::Klinge);
    CHECK_EQ(m.cursor(), 0);
    m.press(MenuKey::Escape, ClassId::Klinge);
    CHECK(!m.open());
    // Resume closes
    m.press(MenuKey::Escape, ClassId::Klinge);
    CHECK(m.press(MenuKey::Confirm, ClassId::Klinge).kind == MenuCommand::Kind::None);
    CHECK(!m.open());
}

TEST("Menue: Untermenues, Esc fuehrt zurueck, Beenden") {
    game::PauseMenu m;
    m.press(MenuKey::Escape, ClassId::Klinge);
    m.press(MenuKey::Down, ClassId::Klinge);  // Controls
    m.press(MenuKey::Confirm, ClassId::Klinge);
    CHECK(m.page() == MenuPage::Controls);
    CHECK_EQ(m.backEntry(), 0);
    m.press(MenuKey::Escape, ClassId::Klinge);  // back, cursor on the submenu's entry
    CHECK(m.page() == MenuPage::Main);
    CHECK_EQ(m.cursor(), int(game::MenuEntry::Controls));
    CHECK(m.activate(int(game::MenuEntry::Controls), ClassId::Klinge).kind == MenuCommand::Kind::None);
    CHECK(m.page() == MenuPage::Controls);
    m.activate(m.backEntry(), ClassId::Klinge);  // "Back" by click
    CHECK(m.page() == MenuPage::Main);
    const MenuCommand q = m.activate(int(game::MenuEntry::Quit), ClassId::Klinge);
    CHECK(q.kind == MenuCommand::Kind::Quit);
    CHECK(!m.open());
}

TEST("Menue: Klassenwahl startet bei der aktiven Klasse, Maus und Tastatur") {
    game::PauseMenu m;
    m.press(MenuKey::Escape, ClassId::Feldscher);
    m.activate(int(game::MenuEntry::SwapClass), ClassId::Feldscher);
    CHECK(m.page() == MenuPage::SwapClass);
    CHECK_EQ(m.cursor(), int(ClassId::Feldscher));
    CHECK_EQ(m.entries(), int(ClassId::Count) + 1);
    CHECK_EQ(m.backEntry(), int(ClassId::Count));
    // the current class again: closes without a swap
    CHECK(m.press(MenuKey::Confirm, ClassId::Feldscher).kind == MenuCommand::Kind::None);
    CHECK(!m.open());
    // keyboard: one down from Feldscher is Klinge
    m.press(MenuKey::Escape, ClassId::Feldscher);
    m.press(MenuKey::Down, ClassId::Feldscher);
    m.press(MenuKey::Down, ClassId::Feldscher);
    m.press(MenuKey::Confirm, ClassId::Feldscher);
    m.press(MenuKey::Down, ClassId::Feldscher);
    MenuCommand c = m.press(MenuKey::Confirm, ClassId::Feldscher);
    CHECK(c.kind == MenuCommand::Kind::SwapClass);
    CHECK(c.cls == ClassId::Klinge);
    CHECK(!m.open());
    // mouse: hover moves the cursor, out-of-range clicks and hovers are ignored, a click picks
    m.press(MenuKey::Escape, ClassId::Klinge);
    m.activate(int(game::MenuEntry::SwapClass), ClassId::Klinge);
    m.hover(int(ClassId::Bollwerk));
    CHECK_EQ(m.cursor(), int(ClassId::Bollwerk));
    m.hover(99);
    CHECK_EQ(m.cursor(), int(ClassId::Bollwerk));
    CHECK(m.activate(-1, ClassId::Klinge).kind == MenuCommand::Kind::None);
    CHECK(m.page() == MenuPage::SwapClass);
    m.press(MenuKey::Escape, ClassId::Klinge);  // back to Main, cursor on "Swap Class"
    CHECK_EQ(m.cursor(), int(game::MenuEntry::SwapClass));
    m.activate(int(game::MenuEntry::SwapClass), ClassId::Klinge);
    c = m.activate(int(ClassId::Schuetze), ClassId::Klinge);
    CHECK(c.kind == MenuCommand::Kind::SwapClass);
    CHECK(c.cls == ClassId::Schuetze);
    for (int i = 0; i < int(ClassId::Count); ++i) CHECK(std::string(game::PauseMenu::classWeapon(ClassId(i))).size() > 0);
}

TEST("Steuerung: Tabelle vollstaendig, Esc ist das Menue, keine doppelten Spieltasten") {
    const auto& t = game::controlBindings();
    for (int i = 0; i < game::CONTROL_COUNT; ++i) {
        const game::ControlBinding& b = t[size_t(i)];
        CHECK_EQ(int(b.id), i);
        CHECK(b.action != nullptr);
        if (b.keyLabel) CHECK(std::string(b.action).size() > 0);
        CHECK(std::string(game::controlGroupName(b.group)).size() > 0);
    }
    CHECK(t[0].keyLabel != nullptr);  // a row without label continues the one before
    CHECK_EQ(game::controlBinding(game::Control::Menu).keys[0], game::key::ESCAPE);
    // a key drives one thing outside the menu (the menu reuses W/S: gameplay is blocked while it is open)
    std::set<int> used;
    int dup = 0;
    for (const game::ControlBinding& b : t) {
        if (b.group == game::ControlGroup::Menu && b.id != game::Control::Menu) continue;
        for (int k : b.keys)
            if (k) dup += used.insert(k).second ? 0 : 1;
    }
    CHECK_EQ(dup, 0);
    for (int k = 0; k < game::SKILL_SLOTS; ++k) CHECK(game::controlBinding(game::Control::Skills).keys[size_t(k)] == game::key::NUM_1 + k);
    const std::string hint = game::controlHintLine();
    CHECK(hint.rfind("ESC MENUE", 0) == 0);
    CHECK(hint.find("1-4") != std::string::npos);
}

TEST("Gruppe: Klassentausch gibt dem Bot der neuen Klasse die alte") {
    game::Party p;
    const int me = game::addPlayer(p, 0, ClassId::Klinge);
    game::fillWithBots(p, 7, game::PARTY_SIZE);
    const int tanks = p.count(game::PartyRole::Tank), healers = p.count(game::PartyRole::Healer);
    int tankSlot = -1;
    for (int i = 0; i < game::PARTY_SIZE; ++i)
        if (p.slots[size_t(i)].cls == ClassId::Bollwerk) tankSlot = i;
    CHECK(tankSlot >= 0);
    CHECK_EQ(game::swapClass(p, me, ClassId::Bollwerk), tankSlot);
    CHECK(p.slots[size_t(me)].cls == ClassId::Bollwerk);
    CHECK(p.slots[size_t(tankSlot)].cls == ClassId::Klinge);
    CHECK(game::botProfile(p.slots[size_t(tankSlot)].roster).cls == ClassId::Klinge);  // a Klinge companion took the seat
    CHECK_EQ(p.count(game::PartyRole::Tank), tanks);
    CHECK_EQ(p.count(game::PartyRole::Healer), healers);
    std::set<int> rosters;
    for (const game::PartySlot& s : p.slots)
        if (s.kind == game::PartySlot::Kind::Bot) CHECK(rosters.insert(s.roster).second);  // no companion twice
    CHECK_EQ(game::swapClass(p, me, ClassId::Bollwerk), -1);  // already that class
    game::Party solo;
    const int only = game::addPlayer(solo, 0, ClassId::Klinge);
    CHECK_EQ(game::swapClass(solo, only, ClassId::Schuetze), -1);
    CHECK(solo.slots[size_t(only)].cls == ClassId::Schuetze);
    for (int r = 0; r < game::botRosterSize(); ++r) CHECK_EQ(game::botProfile(r).look, game::classLook(game::botProfile(r).cls));  // players look like companions
}

namespace {
struct MenuSim {
    Heightfield hf;
    std::unique_ptr<game::WorldSim> sim;
    MenuSim() {
        hf.seed = 1337;
        sim = std::make_unique<game::WorldSim>(hf, 1, [](float, float, float, std::vector<Collider>&) {});
        sim->enemyGroupsTarget = 0;
    }
};
}  // namespace

TEST("Simulation: Klassenwechsel des Spielers an Ort und Stelle") {
    MenuSim f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), ClassId::Klinge);
    CHECK_EQ(f.sim->player().look, game::classLook(ClassId::Klinge));
    CHECK_EQ(f.sim->fillParty(), 4);
    const size_t actors = f.sim->actors().size();
    const int tanks = f.sim->party().count(game::PartyRole::Tank), healers = f.sim->party().count(game::PartyRole::Healer);
    {
        game::Actor& p = f.sim->player();
        p.hp = p.maxHp * 0.5f;
        p.energy = 0;
        CHECK(f.sim->useSkill(p, 3, 0));  // Ueberdruck: cooldown + self buff
        CHECK(p.cooldown[3] > 0);
        CHECK(p.fx.powerTime > 0);
    }
    const Vec3 at = f.sim->player().anim.pos;
    const int id = f.sim->player().id;
    CHECK(f.sim->swapPlayerClass(ClassId::Bollwerk));
    CHECK(!f.sim->swapPlayerClass(ClassId::Bollwerk));
    const game::Actor& p = f.sim->player();
    CHECK_EQ(p.id, id);
    CHECK(p.cls == ClassId::Bollwerk);
    CHECK_EQ(p.look, game::classLook(ClassId::Bollwerk));
    CHECK_NEAR(p.maxHp, game::classDef(ClassId::Bollwerk).maxHp, 1e-4);
    CHECK_NEAR(p.hp / p.maxHp, 0.5f, 1e-4);
    CHECK_NEAR(p.energy, p.maxEnergy, 1e-4);
    CHECK_NEAR(p.fx.powerTime, 0, 1e-6);
    for (float cd : p.cooldown) CHECK_NEAR(cd, 0, 1e-6);
    CHECK_NEAR(length(p.anim.pos - at), 0, 1e-5);
    CHECK(p.anim.attackStyle == game::AttackStyle::SabreShield);
    CHECK(f.sim->party().slots[size_t(p.slot)].cls == ClassId::Bollwerk);
    // the companion tank switched to Klinge: same group size, roles kept, every actor matches its seat
    CHECK_EQ(f.sim->actors().size(), actors);
    CHECK_EQ(f.sim->party().count(game::PartyRole::Tank), tanks);
    CHECK_EQ(f.sim->party().count(game::PartyRole::Healer), healers);
    std::set<std::string> names;
    for (const game::Actor& a : f.sim->actors()) {
        CHECK(a.slot >= 0);
        CHECK(a.cls == f.sim->party().slots[size_t(a.slot)].cls);
        CHECK_EQ(a.look, game::classLook(a.cls));
        CHECK(a.hp <= a.maxHp);
        CHECK(names.insert(a.name).second);
    }
    // the new kit works: Bollwerk skill 2 (self guard), then a basic attack swings sabre-and-shield
    game::Actor& pm = f.sim->player();
    CHECK(f.sim->useSkill(pm, 1, 0));  // Dampfschild
    CHECK(pm.fx.guardTime > 0);
    game::PlayerInput atk;
    atk.attack = true;
    f.sim->update(1.0f / 60, atk);
    for (int i = 0; i < 10; ++i) f.sim->update(1.0f / 60, {});
    CHECK(f.sim->player().anim.attackStyle == game::AttackStyle::SabreShield);
    // and back again, also solo
    CHECK(f.sim->swapPlayerClass(ClassId::Klinge));
    CHECK(f.sim->player().cls == ClassId::Klinge);
    while (f.sim->removeBot()) {
    }
    CHECK(f.sim->swapPlayerClass(ClassId::Schuetze));
    CHECK(f.sim->player().cls == ClassId::Schuetze);
    CHECK_EQ(f.sim->player().look, game::classLook(ClassId::Schuetze));
}

// ---- HUD icons (game/ui/skill_icons.*)
#include "game/ui/skill_icons.hpp"

TEST("HUD-Symbole: jedes Symbol sichtbar, keins fuellt die Zelle, alle verschieden, deterministisch") {
    const game::IconAtlas a = game::bakeHudIcons(48);
    CHECK_EQ(a.width, 48 * game::HUD_ICONS);
    CHECK_EQ(a.rgba.size(), size_t(a.width) * size_t(a.height) * 4);
    std::vector<std::vector<uint8_t>> alpha(game::HUD_ICONS);
    for (int i = 0; i < game::HUD_ICONS; ++i) {
        int covered = 0;
        for (int y = 0; y < a.cell; ++y)
            for (int x = 0; x < a.cell; ++x) {
                const uint8_t v = a.rgba[(size_t(y) * size_t(a.width) + size_t(i * a.cell + x)) * 4 + 3];
                alpha[size_t(i)].push_back(v);
                covered += v > 127;
            }
        const float k = float(covered) / float(a.cell * a.cell);
        CHECK(k > 0.06f);
        CHECK(k < 0.7f);
    }
    for (int i = 0; i < game::HUD_ICONS; ++i)
        for (int j = i + 1; j < game::HUD_ICONS; ++j) {
            int diff = 0;
            for (size_t p = 0; p < alpha[size_t(i)].size(); ++p) diff += (alpha[size_t(i)][p] > 127) != (alpha[size_t(j)][p] > 127);
            CHECK(diff > a.cell * a.cell / 20);
        }
    CHECK(game::bakeHudIcons(48).rgba == a.rgba);
    CHECK(game::iconFor(game::SkillEffect::Heal) == game::HudIcon::Heal);
}
