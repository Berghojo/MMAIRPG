#pragma once
#include <cstdint>

#include "game/content/district_defs.hpp"
#include "game/content/maps.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/party.hpp"
#include "game/sim/sound_mix.hpp"

namespace game {

/** Pages of the Escape menu; Closed = playing. */
enum class MenuPage : uint8_t { Closed, Main, Controls, Sound, SwapClass, Developer, Travel, Titan, Arena };
/** Entries of the main page, top to bottom. */
enum class MenuEntry : uint8_t { Resume, Controls, Sound, Drama, Lens, Headwear, SwapClass, Developer, Quit, Count };
/** Entries of the sound page: one slider per group, then the voice of the own hero. */
constexpr int TONE_ENTRY = MIX_GROUPS;
enum class DeveloperEntry : uint8_t { Look, Level, Skins, Unharmed, Weather, Allies, Arena, Travel, Titan, Count };
enum class ArenaEntry : uint8_t { Horde, Size, Faction, Waves, Duel, Rival, Rivals, Titan, TitanKind, Turns, Picture, Leave, Count };
/** Keyboard input the menu understands (the client maps keys to these through the controls table). */
enum class MenuKey : uint8_t { Escape, Up, Down, Left, Right, Confirm };

/** What the client has to do after a menu input. */
struct MenuCommand {
    enum class Kind : uint8_t { None, Quit, NextDrama, ChangeVolume, NextVoiceTone, ToggleHeadwear, ToggleLens, SwapClass, Look, NextLevel, AllSkins, ToggleUnharmed, NextWeather, CallAllies, Travel, TitanPhase, CallHorde, NextHordeSize, NextHordeFaction, ToggleHordeWaves, CallRivals, NextRival, NextRivalCount, CallTitan, NextTitan, ToggleTurns, TogglePicture, LeaveArena } kind = Kind::None;
    ClassId cls = ClassId::Klinge;  // SwapClass: the class to switch to
    Sex sex = Sex::Female;          // SwapClass: the sex of its look
    MapId map = MapId::Count;
    DistrictPhase phase = DistrictPhase::Count;
    MixGroup group = MixGroup::Count;  // ChangeVolume: what gets louder or quieter by so many steps
    int steps = 0;
};

/**
 * The pause menu's state machine (no drawing, no GLFW): Escape opens it, backs out of a submenu, or closes it
 * from the main page; Up/Down move the cursor (wrapping), Confirm activates it; a mouse click activates an entry
 * directly, hovering moves the cursor. Pages: Main, Sound (Left/Right move the slider under the cursor), Developer with its own pages Arena, Travel and Titan, Controls (only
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
    int backEntry() const { return page_ == MenuPage::Main || page_ == MenuPage::Closed ? -1 : entries() - 1; }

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
    static const char* phaseLabel(DistrictPhase phase);
    /** German weapon line of a class for the swap page ("SAEBEL + TURMSCHILD"). */
    static const char* classWeapon(ClassId c);

private:
    void leavePage();
    MenuCommand changeVolume(int steps) const;
    MenuCommand activateDeveloper(DeveloperEntry entry);
    MenuCommand activateArena(ArenaEntry entry);
    void openPage(MenuPage p, int cursor) { page_ = p, cursor_ = cursor; }
    MenuPage page_ = MenuPage::Closed;
    int cursor_ = 0;
    Sex sex_ = Sex::Female;
};

}  // namespace game
