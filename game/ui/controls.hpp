#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace game {

/** Key codes of the bindings below. They are GLFW's values (GLFW_KEY_* / GLFW_MOUSE_BUTTON_*); the logic library
 *  does not include GLFW, so game.cpp static_asserts that every constant matches its GLFW name. */
namespace key {
constexpr int SPACE = 32, MINUS = 45, SLASH = 47, NUM_1 = 49, NUM_2 = 50, NUM_3 = 51, NUM_4 = 52, EQUAL = 61;
constexpr int NUM_5 = 53, NUM_6 = 54, NUM_7 = 55, NUM_8 = 56;
constexpr int I = 73, K = 75, Q = 81, R = 82, TAB = 258;
constexpr int A = 65, C = 67, D = 68, E = 69, F = 70, J = 74, L = 76, M = 77, N = 78, O = 79, P = 80, S = 83, T = 84, V = 86, W = 87, X = 88, Y = 89, Z = 90;
constexpr int RIGHT_BRACKET = 93, ESCAPE = 256, ENTER = 257, DELETE_KEY = 261, RIGHT = 262, LEFT = 263, DOWN = 264, UP = 265;
constexpr int F1 = 290, F2 = 291, F3 = 292, F4 = 293, F5 = 294, F6 = 295, F7 = 296, F8 = 297, F9 = 298, F10 = 299, F11 = 300;
constexpr int KP_SUBTRACT = 333, KP_ADD = 334, KP_ENTER = 335, LEFT_SHIFT = 340, RIGHT_SHIFT = 344;
constexpr int MOUSE_LEFT = 0, MOUSE_RIGHT = 1;
}  // namespace key

/** Everything the client reacts to. The input code in game.cpp reads keys only through these (controlBinding),
 *  and the menu's controls page and the HUD hint line are built from the same table, so they cannot drift apart. */
enum class Control : uint8_t {
    MoveForward, MoveBack, MoveLeft, MoveRight, Sprint, Jump, Dodge,
    Attack, Skills, ToggleWeapon, Interact,
    LockOn, TurnLeft, TurnRight, Zoom,
    PartyPanel, PartyFill, PartyRemove, MinimapNorth, DistrictMap, WorldPanel,
    Mute, VolumeUp, VolumeDown,
    Menu, HeroMenu, HeroClear, HeroPage, HeroTurn, HeroZoom, Evolution, EvolutionApply, EvolutionUndo, EvolutionReset, EvolutionNext, Legendary, MenuUp, MenuDown, MenuLeft, MenuRight, MenuConfirm,
    Hud, Quality, Profiler, Shadows, Ssao, Bloom, Fxaa, Grass, Vegetation, Style, Fullscreen, TimeLapse,
    Count
};

enum class ControlGroup : uint8_t { Movement, Combat, Camera, Party, Sound, Menu, Display, Count };

struct ControlBinding {
    Control id;
    ControlGroup group;
    std::array<int, 8> keys;  // key::* codes, 0 = unused (Skills: slot i = keys[i])
    int mouse;                // key::MOUSE_* button, or -1
    const char* keyLabel;     // German key text for the controls page; nullptr = listed with the row before
    const char* action;       // German description
    const char* hint;         // short text for the HUD hint line (with keyLabel), nullptr = not in it
};

constexpr int CONTROL_COUNT = int(Control::Count);
/** The table, in Control order (one row per Control). */
const std::array<ControlBinding, CONTROL_COUNT>& controlBindings();
inline const ControlBinding& controlBinding(Control c) { return controlBindings()[size_t(c)]; }
/** German heading of a group ("BEWEGUNG", ...). */
const char* controlGroupName(ControlGroup g);
/** "WASD LAUFEN · RMB HALTEN KAMERA · ..." from the rows with a hint. */
std::string controlHintLine();

}  // namespace game
