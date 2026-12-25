#include "game/ui/pause_menu.hpp"

namespace game {

int PauseMenu::entries() const {
    switch (page_) {
        case MenuPage::Main: return int(MenuEntry::Count);
        case MenuPage::Controls: return 1;                         // Back
        case MenuPage::SwapClass: return SEX_ENTRY + 2;
        case MenuPage::Closed: break;
    }
    return 0;
}

MenuCommand PauseMenu::press(MenuKey k, ClassId current, Sex currentSex) {
    switch (k) {
        case MenuKey::Escape:
            if (page_ == MenuPage::Closed) openPage(MenuPage::Main, 0);
            else if (page_ == MenuPage::Main) close();
            else openPage(MenuPage::Main, int(page_ == MenuPage::Controls ? MenuEntry::Controls : MenuEntry::SwapClass));
            return {};
        case MenuKey::Up:
        case MenuKey::Down: {
            const int n = entries();
            if (n > 0) cursor_ = (cursor_ + (k == MenuKey::Up ? n - 1 : 1)) % n;
            return {};
        }
        case MenuKey::Confirm: return open() ? activate(cursor_, current, currentSex) : MenuCommand{};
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
                case MenuEntry::SwapClass:
                    openPage(MenuPage::SwapClass, int(current));
                    sex_ = currentSex;
                    break;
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
        case MenuEntry::SwapClass: return "KLASSE WECHSELN";
        case MenuEntry::Quit: return "SPIEL BEENDEN";
        case MenuEntry::Count: break;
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
