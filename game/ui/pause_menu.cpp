#include "game/ui/pause_menu.hpp"

namespace game {

int PauseMenu::entries() const {
    switch (page_) {
        case MenuPage::Main: return int(MenuEntry::Count);
        case MenuPage::Controls: return 1;                         // Back
        case MenuPage::Sound: return TONE_ENTRY + 2;
        case MenuPage::SwapClass: return SEX_ENTRY + 2;
        case MenuPage::Developer: return int(DeveloperEntry::Count) + 1;
        case MenuPage::Travel: return MAP_COUNT + 1;
        case MenuPage::Titan: return int(DistrictPhase::Count) + 1;
        case MenuPage::Arena: return int(ArenaEntry::Count) + 1;
        case MenuPage::Closed: break;
    }
    return 0;
}

MenuCommand PauseMenu::press(MenuKey k, ClassId current, Sex currentSex) {
    switch (k) {
        case MenuKey::Escape:
            if (page_ == MenuPage::Closed) openPage(MenuPage::Main, 0);
            else leavePage();
            return {};
        case MenuKey::Up:
        case MenuKey::Down: {
            const int n = entries();
            if (n > 0) cursor_ = (cursor_ + (k == MenuKey::Up ? n - 1 : 1)) % n;
            return {};
        }
        case MenuKey::Left: return changeVolume(-1);
        case MenuKey::Right: return changeVolume(1);
        case MenuKey::Confirm: return open() ? activate(cursor_, current, currentSex) : MenuCommand{};
    }
    return {};
}

MenuCommand PauseMenu::changeVolume(int steps) const {
    if (page_ != MenuPage::Sound || cursor_ >= MIX_GROUPS) return {};
    MenuCommand louder{MenuCommand::Kind::ChangeVolume};
    louder.group = MixGroup(cursor_);
    louder.steps = steps;
    return louder;
}

void PauseMenu::leavePage() {
    switch (page_) {
        case MenuPage::Controls: return openPage(MenuPage::Main, int(MenuEntry::Controls));
        case MenuPage::Sound: return openPage(MenuPage::Main, int(MenuEntry::Sound));
        case MenuPage::SwapClass: return openPage(MenuPage::Main, int(MenuEntry::SwapClass));
        case MenuPage::Developer: return openPage(MenuPage::Main, int(MenuEntry::Developer));
        case MenuPage::Travel: return openPage(MenuPage::Developer, int(DeveloperEntry::Travel));
        case MenuPage::Titan: return openPage(MenuPage::Developer, int(DeveloperEntry::Titan));
        case MenuPage::Arena: return openPage(MenuPage::Developer, int(DeveloperEntry::Arena));
        case MenuPage::Main:
        case MenuPage::Closed: return close();
    }
}

MenuCommand PauseMenu::activateDeveloper(DeveloperEntry entry) {
    switch (entry) {
        case DeveloperEntry::Look: close(); return {MenuCommand::Kind::Look};
        case DeveloperEntry::Level: return {MenuCommand::Kind::NextLevel};
        case DeveloperEntry::Skins: return {MenuCommand::Kind::AllSkins};
        case DeveloperEntry::Unharmed: return {MenuCommand::Kind::ToggleUnharmed};
        case DeveloperEntry::Weather: return {MenuCommand::Kind::NextWeather};
        case DeveloperEntry::Allies: close(); return {MenuCommand::Kind::CallAllies};
        case DeveloperEntry::Arena: openPage(MenuPage::Arena, 0); break;
        case DeveloperEntry::Travel: openPage(MenuPage::Travel, 0); break;
        case DeveloperEntry::Titan: openPage(MenuPage::Titan, int(DistrictPhase::Encounter)); break;
        case DeveloperEntry::Count: break;
    }
    return {};
}

MenuCommand PauseMenu::activateArena(ArenaEntry entry) {
    switch (entry) {
        case ArenaEntry::Horde: close(); return {MenuCommand::Kind::CallHorde};
        case ArenaEntry::Size: return {MenuCommand::Kind::NextHordeSize};
        case ArenaEntry::Faction: return {MenuCommand::Kind::NextHordeFaction};
        case ArenaEntry::Waves: return {MenuCommand::Kind::ToggleHordeWaves};
        case ArenaEntry::Duel: close(); return {MenuCommand::Kind::CallRivals};
        case ArenaEntry::Rival: return {MenuCommand::Kind::NextRival};
        case ArenaEntry::Rivals: return {MenuCommand::Kind::NextRivalCount};
        case ArenaEntry::Titan: close(); return {MenuCommand::Kind::CallTitan};
        case ArenaEntry::TitanKind: return {MenuCommand::Kind::NextTitan};
        case ArenaEntry::Picture: return {MenuCommand::Kind::TogglePicture};
        case ArenaEntry::Turns: return {MenuCommand::Kind::ToggleTurns};
        case ArenaEntry::Leave: close(); return {MenuCommand::Kind::LeaveArena};
        case ArenaEntry::Count: break;
    }
    return {};
}

MenuCommand PauseMenu::activate(int i, ClassId current, Sex currentSex) {
    if (i < 0 || i >= entries()) return {};
    if (i == backEntry()) {
        press(MenuKey::Escape, current, currentSex);
        return {};
    }
    switch (page_) {
        case MenuPage::Main:
            switch (MenuEntry(i)) {
                case MenuEntry::Resume: close(); break;
                case MenuEntry::Controls: openPage(MenuPage::Controls, 0); break;
                case MenuEntry::Drama: return {MenuCommand::Kind::NextDrama};
                case MenuEntry::Lens: return {MenuCommand::Kind::ToggleLens};
                case MenuEntry::Sound: openPage(MenuPage::Sound, 0); break;
                case MenuEntry::Headwear: return {MenuCommand::Kind::ToggleHeadwear};
                case MenuEntry::SwapClass:
                    openPage(MenuPage::SwapClass, int(current));
                    sex_ = currentSex;
                    break;
                case MenuEntry::Developer: openPage(MenuPage::Developer, 0); break;
                case MenuEntry::Quit: close(); return {MenuCommand::Kind::Quit};
                case MenuEntry::Count: break;
            }
            return {};
        case MenuPage::SwapClass: {
            if (i == SEX_ENTRY) {
                sex_ = sex_ == Sex::Male ? Sex::Female : Sex::Male;
                return {};
            }
            close();
            const ClassId c = ClassId(i);
            if (c == current && sex_ == currentSex) return {};
            return {MenuCommand::Kind::SwapClass, c, sex_};
        }
        case MenuPage::Sound: return i == TONE_ENTRY ? MenuCommand{MenuCommand::Kind::NextVoiceTone} : MenuCommand{};
        case MenuPage::Developer: return activateDeveloper(DeveloperEntry(i));
        case MenuPage::Arena: return activateArena(ArenaEntry(i));
        case MenuPage::Travel: {
            close();
            MenuCommand travel{MenuCommand::Kind::Travel};
            travel.map = MapId(i);
            return travel;
        }
        case MenuPage::Titan: {
            close();
            MenuCommand titan{MenuCommand::Kind::TitanPhase};
            titan.phase = DistrictPhase(i);
            return titan;
        }
        case MenuPage::Controls:
        case MenuPage::Closed: break;
    }
    return {};
}

void PauseMenu::hover(int i) {
    if (i >= 0 && i < entries()) cursor_ = i;
}

const char* PauseMenu::entryLabel(MenuEntry e) {
    switch (e) {
        case MenuEntry::Resume: return "WEITERSPIELEN";
        case MenuEntry::Controls: return "STEUERUNG";
        case MenuEntry::Drama: return "KAMPFEFFEKTE";
        case MenuEntry::Lens: return "LINSENEFFEKTE";
        case MenuEntry::Sound: return "TON UND LAUTSTAERKE";
        case MenuEntry::Headwear: return "KOPFBEDECKUNG";
        case MenuEntry::SwapClass: return "KLASSE WECHSELN";
        case MenuEntry::Developer: return "ENTWICKLER";
        case MenuEntry::Quit: return "SPIEL BEENDEN";
        case MenuEntry::Count: break;
    }
    return "";
}

const char* PauseMenu::phaseLabel(DistrictPhase phase) {
    switch (phase) {
        case DistrictPhase::Normal: return "ALLTAG";
        case DistrictPhase::Escalation: return "UNRUHEN VOR DEM TITANEN";
        case DistrictPhase::Encounter: return "TITAN WECKEN";
        case DistrictPhase::Aftermath: return "NACH DEM KAMPF";
        case DistrictPhase::Reconstruction: return "WIEDERAUFBAU";
        case DistrictPhase::Restored: return "WIEDERHERGESTELLT";
        case DistrictPhase::Count: break;
    }
    return "";
}

const char* PauseMenu::classWeapon(ClassId c) {
    switch (c) {
        case ClassId::Bollwerk: return "DAMPFHAMMER + TURMSCHILD";
        case ClassId::Feldscher: return "LATERNENSTAB";
        case ClassId::Klinge: return "ZWEI HACKMESSER";
        case ClassId::Schuetze: return "DAMPFGEWEHR";
        case ClassId::Ronin: return "GROSSKATANA";
        case ClassId::Count: break;
    }
    return "";
}

}  // namespace game
