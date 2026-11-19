#pragma once
#include <cstdint>

#include "game/sim/classes.hpp"
#include "game/sim/party.hpp"

namespace game {

/** Pages of the Escape menu; Closed = playing. */
enum class MenuPage : uint8_t { Closed, Main, Controls, SwapClass };
/** Entries of the main page, top to bottom. */
enum class MenuEntry : uint8_t { Resume, Controls, SwapClass, Quit, Count };
/** Keyboard input the menu understands (the client maps keys to these through the controls table). */
enum class MenuKey : uint8_t { Escape, Up, Down, Confirm };

/** What the client has to do after a menu input. */
struct MenuCommand {
    enum class Kind : uint8_t { None, Quit, SwapClass } kind = Kind::None;
    ClassId cls = ClassId::Klinge;  // SwapClass: the class to switch to
    Sex sex = Sex::Female;          // SwapClass: the sex of its look
};

/**
 * The pause menu's state machine (no drawing, no GLFW): Escape opens it, backs out of a submenu, or closes it
 * from the main page; Up/Down move the cursor (wrapping), Confirm activates it; a mouse click activates an entry
 * directly, hovering moves the cursor. Pages: Main (Resume / Controls / Swap Class / Quit), Controls (only
 * "Back"), SwapClass (the four classes in ClassId order, the sex toggle, then "Back"). The toggle flips the sex the
 * page will pick and keeps the page open; picking a class closes the menu (the current class in the other sex
 * swaps only the look).
 */
class PauseMenu {
public:
    bool open() const { return page_ != MenuPage::Closed; }
    MenuPage page() const { return page_; }
    int cursor() const { return cursor_; }
    /** Selectable entries of the current page (0 when closed). */
    int entries() const;
    /** Index of the "Back" entry on a submenu page (the last one), -1 on Main / Closed. */
    int backEntry() const { return page_ == MenuPage::Controls || page_ == MenuPage::SwapClass ? entries() - 1 : -1; }

    /** `current` / `currentSex` = the player's class and sex now (the swap page starts on them; picking both again
     * changes nothing). */
    MenuCommand press(MenuKey k, ClassId current, Sex currentSex);
    /** A click on entry `i` of the current page (out of range: ignored). */
    MenuCommand activate(int i, ClassId current, Sex currentSex);
    /** The sex the swap page picks (its toggle entry). */
    Sex sex() const { return sex_; }
    /** Index of the sex toggle on the swap page. */
    static constexpr int SEX_ENTRY = int(ClassId::Count);
    /** The mouse is over entry `i`: the cursor follows it. */
    void hover(int i);
    void close() { page_ = MenuPage::Closed, cursor_ = 0; }

    static const char* entryLabel(MenuEntry e);
    /** German weapon line of a class for the swap page ("SAEBEL + TURMSCHILD"). */
    static const char* classWeapon(ClassId c);

private:
    void openPage(MenuPage p, int cursor) { page_ = p, cursor_ = cursor; }
    MenuPage page_ = MenuPage::Closed;
    int cursor_ = 0;
    Sex sex_ = Sex::Female;
};

}  // namespace game
