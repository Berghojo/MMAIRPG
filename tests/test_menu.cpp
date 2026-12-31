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
    m.press(MenuKey::Down, ClassId::Klinge, game::Sex::Female);  // closed: navigation does nothing
    m.press(MenuKey::Confirm, ClassId::Klinge, game::Sex::Female);
    CHECK(!m.open());
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    CHECK(m.page() == MenuPage::Main);
    CHECK_EQ(m.cursor(), 0);
    CHECK_EQ(m.entries(), int(game::MenuEntry::Count));
    m.press(MenuKey::Up, ClassId::Klinge, game::Sex::Female);  // wraps to the last entry
    CHECK_EQ(m.cursor(), int(game::MenuEntry::Quit));
    m.press(MenuKey::Down, ClassId::Klinge, game::Sex::Female);
    CHECK_EQ(m.cursor(), 0);
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    CHECK(!m.open());
    // Resume closes
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    CHECK(m.press(MenuKey::Confirm, ClassId::Klinge, game::Sex::Female).kind == MenuCommand::Kind::None);
    CHECK(!m.open());
}

TEST("Menue: die Kopfbedeckung laesst sich umschalten, ohne das Menue zu verlassen") {
    game::PauseMenu m;
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    CHECK(m.activate(int(game::MenuEntry::Headwear), ClassId::Klinge, game::Sex::Female).kind == MenuCommand::Kind::ToggleHeadwear);
    CHECK(m.page() == MenuPage::Main);
}

TEST("Menue: Kampfeffekte schalten weiter und lassen das Menue offen") {
    game::PauseMenu m;
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    CHECK(m.activate(int(game::MenuEntry::Drama), ClassId::Klinge, game::Sex::Female).kind == MenuCommand::Kind::NextDrama);
    CHECK(m.activate(int(game::MenuEntry::Lens), ClassId::Klinge, game::Sex::Female).kind == MenuCommand::Kind::ToggleLens);
    CHECK(m.page() == MenuPage::Main);
}

TEST("Menue: die Tonseite regelt jede Gruppe mit links und rechts") {
    game::PauseMenu m;
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    CHECK(m.press(MenuKey::Right, ClassId::Klinge, game::Sex::Female).kind == MenuCommand::Kind::None);
    m.activate(int(game::MenuEntry::Sound), ClassId::Klinge, game::Sex::Female);
    CHECK(m.page() == MenuPage::Sound);
    for (int k = 0; k < game::MIX_GROUPS; ++k) {
        m.hover(k);
        const MenuCommand quieter = m.press(MenuKey::Left, ClassId::Klinge, game::Sex::Female);
        CHECK(quieter.kind == MenuCommand::Kind::ChangeVolume);
        CHECK(quieter.group == game::MixGroup(k) && quieter.steps == -1);
        CHECK_EQ(m.press(MenuKey::Right, ClassId::Klinge, game::Sex::Female).steps, 1);
    }
    CHECK(m.activate(game::TONE_ENTRY, ClassId::Klinge, game::Sex::Female).kind == MenuCommand::Kind::NextVoiceTone);
    CHECK(m.page() == MenuPage::Sound);
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    CHECK_EQ(m.cursor(), int(game::MenuEntry::Sound));
}

TEST("Menue: Untermenues, Esc fuehrt zurueck, Beenden") {
    game::PauseMenu m;
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    m.press(MenuKey::Down, ClassId::Klinge, game::Sex::Female);  // Controls
    m.press(MenuKey::Confirm, ClassId::Klinge, game::Sex::Female);
    CHECK(m.page() == MenuPage::Controls);
    CHECK_EQ(m.backEntry(), 0);
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);  // back, cursor on the submenu's entry
    CHECK(m.page() == MenuPage::Main);
    CHECK_EQ(m.cursor(), int(game::MenuEntry::Controls));
    CHECK(m.activate(int(game::MenuEntry::Controls), ClassId::Klinge, game::Sex::Female).kind == MenuCommand::Kind::None);
    CHECK(m.page() == MenuPage::Controls);
    m.activate(m.backEntry(), ClassId::Klinge, game::Sex::Female);  // "Back" by click
    CHECK(m.page() == MenuPage::Main);
    const MenuCommand q = m.activate(int(game::MenuEntry::Quit), ClassId::Klinge, game::Sex::Female);
    CHECK(q.kind == MenuCommand::Kind::Quit);
    CHECK(!m.open());
}

TEST("Menue: Klassenwahl startet bei der aktiven Klasse, Maus und Tastatur") {
    game::PauseMenu m;
    m.press(MenuKey::Escape, ClassId::Feldscher, game::Sex::Female);
    m.activate(int(game::MenuEntry::SwapClass), ClassId::Feldscher, game::Sex::Female);
    CHECK(m.page() == MenuPage::SwapClass);
    CHECK_EQ(m.cursor(), int(ClassId::Feldscher));
    CHECK_EQ(m.entries(), int(ClassId::Count) + 2);
    CHECK_EQ(m.backEntry(), int(ClassId::Count) + 1);
    // the current class again: closes without a swap
    CHECK(m.press(MenuKey::Confirm, ClassId::Feldscher, game::Sex::Female).kind == MenuCommand::Kind::None);
    CHECK(!m.open());
    // keyboard: one down from Feldscher is Klinge
    m.press(MenuKey::Escape, ClassId::Feldscher, game::Sex::Female);
    for (int entry = 0; entry < int(game::MenuEntry::SwapClass); ++entry) m.press(MenuKey::Down, ClassId::Feldscher, game::Sex::Female);
    m.press(MenuKey::Confirm, ClassId::Feldscher, game::Sex::Female);
    m.press(MenuKey::Down, ClassId::Feldscher, game::Sex::Female);
    MenuCommand c = m.press(MenuKey::Confirm, ClassId::Feldscher, game::Sex::Female);
    CHECK(c.kind == MenuCommand::Kind::SwapClass);
    CHECK(c.cls == ClassId::Klinge);
    CHECK(!m.open());
    // mouse: hover moves the cursor, out-of-range clicks and hovers are ignored, a click picks
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    m.activate(int(game::MenuEntry::SwapClass), ClassId::Klinge, game::Sex::Female);
    m.hover(int(ClassId::Bollwerk));
    CHECK_EQ(m.cursor(), int(ClassId::Bollwerk));
    m.hover(99);
    CHECK_EQ(m.cursor(), int(ClassId::Bollwerk));
    CHECK(m.activate(-1, ClassId::Klinge, game::Sex::Female).kind == MenuCommand::Kind::None);
    CHECK(m.page() == MenuPage::SwapClass);
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);  // back to Main, cursor on "Swap Class"
    CHECK_EQ(m.cursor(), int(game::MenuEntry::SwapClass));
    m.activate(int(game::MenuEntry::SwapClass), ClassId::Klinge, game::Sex::Female);
    c = m.activate(int(ClassId::Schuetze), ClassId::Klinge, game::Sex::Female);
    CHECK(c.kind == MenuCommand::Kind::SwapClass);
    CHECK(c.cls == ClassId::Schuetze);
    for (int i = 0; i < int(ClassId::Count); ++i) CHECK(std::string(game::PauseMenu::classWeapon(ClassId(i))).size() > 0);
}

TEST("Menue: Entwicklerseite fuehrt zu Bezirken und Titan und wieder zurueck") {
    const ClassId cls = ClassId::Klinge;
    const game::Sex sex = game::Sex::Female;
    game::PauseMenu m;
    m.press(MenuKey::Escape, cls, sex);
    m.activate(int(game::MenuEntry::Developer), cls, sex);
    CHECK(m.page() == MenuPage::Developer);
    CHECK(m.activate(int(game::DeveloperEntry::Unharmed), cls, sex).kind == MenuCommand::Kind::ToggleUnharmed);
    CHECK(m.page() == MenuPage::Developer);
    CHECK(m.activate(int(game::DeveloperEntry::Allies), cls, sex).kind == MenuCommand::Kind::CallAllies);
    CHECK(!m.open());
    m.press(MenuKey::Escape, cls, sex);
    m.activate(int(game::MenuEntry::Developer), cls, sex);
    m.activate(int(game::DeveloperEntry::Travel), cls, sex);
    CHECK_EQ(m.entries(), game::MAP_COUNT + 1);
    m.press(MenuKey::Escape, cls, sex);
    CHECK(m.page() == MenuPage::Developer);
    CHECK_EQ(m.cursor(), int(game::DeveloperEntry::Travel));
    m.activate(int(game::DeveloperEntry::Travel), cls, sex);
    const MenuCommand travel = m.activate(int(game::MapId::Hafenviertel), cls, sex);
    CHECK(travel.kind == MenuCommand::Kind::Travel);
    CHECK(travel.map == game::MapId::Hafenviertel);
    CHECK(!m.open());
    m.press(MenuKey::Escape, cls, sex);
    m.activate(int(game::MenuEntry::Developer), cls, sex);
    m.activate(int(game::DeveloperEntry::Arena), cls, sex);
    CHECK(m.activate(int(game::ArenaEntry::Size), cls, sex).kind == MenuCommand::Kind::NextHordeSize);
    CHECK(m.activate(int(game::ArenaEntry::Rival), cls, sex).kind == MenuCommand::Kind::NextRival);
    CHECK(m.activate(int(game::ArenaEntry::TitanKind), cls, sex).kind == MenuCommand::Kind::NextTitan);
    CHECK(m.activate(int(game::ArenaEntry::Picture), cls, sex).kind == MenuCommand::Kind::TogglePicture);
    CHECK(m.activate(int(game::ArenaEntry::Turns), cls, sex).kind == MenuCommand::Kind::ToggleTurns);
    CHECK(m.page() == MenuPage::Arena);
    m.press(MenuKey::Escape, cls, sex);
    CHECK_EQ(m.cursor(), int(game::DeveloperEntry::Arena));
    m.activate(int(game::DeveloperEntry::Arena), cls, sex);
    CHECK(m.activate(int(game::ArenaEntry::Horde), cls, sex).kind == MenuCommand::Kind::CallHorde);
    CHECK(!m.open());
    m.press(MenuKey::Escape, cls, sex);
    m.activate(int(game::MenuEntry::Developer), cls, sex);
    m.activate(int(game::DeveloperEntry::Titan), cls, sex);
    const MenuCommand titan = m.press(MenuKey::Confirm, cls, sex);
    CHECK(titan.kind == MenuCommand::Kind::TitanPhase);
    CHECK(titan.phase == game::DistrictPhase::Encounter);
}

TEST("Entwickler: ein unverwundbarer Held verliert kein Leben") {
    Heightfield hf;
    const auto leftAfterBlow = [&hf](bool unharmed) {
        const auto owned = std::make_unique<game::WorldSim>(hf, 1, [](float, float, float, std::vector<Collider>&) {});
        game::WorldSim& sim = *owned;
        sim.spawnPlayer("P", sim.findSpawn(0, 0), ClassId::Klinge);
        sim.keepHeroUnharmed(unharmed);
        game::Telegraph blow;
        blow.center = {sim.player().anim.pos.x, sim.player().anim.pos.z};
        blow.windup = 0.05f;
        blow.amount = 50;
        sim.followWorld({}, {blow});
        for (int i = 0; i < 12; ++i) sim.update(1.0f / 60.0f, {});
        return sim.player().hp / sim.player().maxHp;
    };
    CHECK(leftAfterBlow(false) < 1.0f);
    CHECK_EQ(leftAfterBlow(true), 1.0f);
}

TEST("Menue: Geschlecht umschalten, gleiche Klasse wechselt nur das Aussehen") {
    game::PauseMenu m;
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Female);
    m.activate(int(game::MenuEntry::SwapClass), ClassId::Klinge, game::Sex::Female);
    CHECK(m.sex() == game::Sex::Female);
    CHECK(m.activate(game::PauseMenu::SEX_ENTRY, ClassId::Klinge, game::Sex::Female).kind == MenuCommand::Kind::None);
    CHECK(m.open());  // the toggle keeps the page open
    CHECK(m.sex() == game::Sex::Male);
    const MenuCommand c = m.activate(int(ClassId::Klinge), ClassId::Klinge, game::Sex::Female);
    CHECK(c.kind == MenuCommand::Kind::SwapClass);
    CHECK(c.cls == ClassId::Klinge && c.sex == game::Sex::Male);
    CHECK(!m.open());
    // reopening starts on the player's sex again
    m.press(MenuKey::Escape, ClassId::Klinge, game::Sex::Male);
    m.activate(int(game::MenuEntry::SwapClass), ClassId::Klinge, game::Sex::Male);
    CHECK(m.sex() == game::Sex::Male);
}

TEST("Klassenfiguren: zehn Aussehen, je Klasse eins pro Geschlecht") {
    std::set<int> looks;
    for (int c = 0; c < int(ClassId::Count); ++c)
        for (game::Sex sex : {game::Sex::Male, game::Sex::Female}) {
            const int look = game::classLook(ClassId(c), sex);
            CHECK(look >= 0 && look < game::CLASS_LOOKS);
            CHECK(game::lookSex(look) == sex);
            looks.insert(look);
        }
    CHECK_EQ(int(looks.size()), game::CLASS_LOOKS);
    std::set<int> first;
    for (int c = 0; c < int(ClassId::Count); ++c) first.insert(game::classLook(ClassId(c)));
    CHECK(first == std::set<int>({0, 1, 2, 3, 8}));
    game::Sex sex{};
    CHECK(game::parseSex("w", sex) && sex == game::Sex::Female);
    CHECK(game::parseSex("Maennlich", sex) && sex == game::Sex::Male);
    CHECK(!game::parseSex("x", sex));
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
    CHECK(hint.find("1-5") != std::string::npos);
}

TEST("Gruppe: Klassentausch gibt dem Bot der neuen Klasse die alte") {
    game::Party p;
    const int me = game::addPlayer(p, 0, ClassId::Klinge);
    game::fillWithBots(p, 7, game::PARTY_SIZE);
    const int tanks = p.count(game::PartyRole::Tank), healers = p.count(game::PartyRole::Healer);
    int tankSlot = -1;
    for (int i = 0; i < game::PARTY_SIZE; ++i)
        if (p.slots[size_t(i)].cls == ClassId::Bollwerk && tankSlot < 0) tankSlot = i;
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
    for (int r = 0; r < game::botRosterSize(); ++r) {  // players look like companions of their class and sex
        const game::BotProfile& b = game::botProfile(r);
        CHECK_EQ(b.look, game::classLook(b.cls, game::lookSex(b.look)));
    }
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
    CHECK_EQ(f.sim->fillParty(game::GROUP_SIZE), 4);
    const size_t actors = f.sim->actors().size();
    const int tanks = f.sim->party().count(game::PartyRole::Tank), healers = f.sim->party().count(game::PartyRole::Healer);
    {
        const auto p = [&]() -> game::Actor& { return f.sim->player(); };
        p().hp = p().maxHp * 0.5f;
        p().energy = 0;
        CHECK(f.sim->useSkill(p(), 3, 0));
        CHECK(p().cooldown[3] > 0);
        CHECK(p().ability.slot == 3);
    }
    const Vec3 at = f.sim->player().anim.pos;
    const int id = f.sim->player().id;
    CHECK(f.sim->swapPlayerClass(ClassId::Bollwerk));
    CHECK(!f.sim->swapPlayerClass(ClassId::Bollwerk));
    const auto p = [&]() -> const game::Actor& { return f.sim->player(); };
    CHECK_EQ(p().id, id);
    CHECK(p().cls == ClassId::Bollwerk);
    CHECK_EQ(p().look, game::classLook(ClassId::Bollwerk, game::Sex::Female));  // the Klinge was a woman: so is the Bollwerk
    CHECK_NEAR(p().maxHp, game::classDef(ClassId::Bollwerk).maxHp, 1e-4);
    CHECK_NEAR(p().hp / p().maxHp, 0.5f, 1e-4);
    CHECK_NEAR(p().energy, p().maxEnergy, 1e-4);
    CHECK(!game::runningAbility(p()));
    for (float cd : p().cooldown) CHECK_NEAR(cd, 0, 1e-6);
    CHECK_NEAR(length(p().anim.pos - at), 0, 1e-5);
    CHECK(p().anim.attackStyle == game::AttackStyle::SabreShield);
    CHECK(f.sim->party().slots[size_t(p().slot)].cls == ClassId::Bollwerk);
    // the companion tank switched to Klinge: same group size, roles kept, every actor matches its seat
    CHECK_EQ(f.sim->actors().size(), actors);
    CHECK_EQ(f.sim->party().count(game::PartyRole::Tank), tanks);
    CHECK_EQ(f.sim->party().count(game::PartyRole::Healer), healers);
    std::set<std::string> names;
    for (const game::Actor& a : f.sim->actors()) {
        CHECK(a.slot >= 0);
        CHECK(a.cls == f.sim->party().slots[size_t(a.slot)].cls);
        CHECK_EQ(a.look, game::classLook(a.cls, game::lookSex(a.look)));  // every look wears its class
        CHECK(a.hp <= a.maxHp);
        CHECK(names.insert(a.name).second);
    }
    const auto pm = [&]() -> game::Actor& { return f.sim->player(); };
    CHECK(f.sim->useSkill(pm(), 1, 0));
    for (int i = 0; i < 80; ++i) f.sim->update(1.0f / 60, {});
    CHECK(pm().fx.guardTime > 0);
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
    CHECK_EQ(f.sim->player().look, game::classLook(ClassId::Schuetze, game::Sex::Female));
}

// ---- HUD glyphs (game/ui/hud_icons.*)
#include "game/ui/hud_icons.hpp"

TEST("HUD-Symbole: jedes Symbol sichtbar, keins fuellt die Zelle, alle verschieden, deterministisch") {
    const game::HudIconAtlas a = game::bakeHudIcons(48);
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
}
