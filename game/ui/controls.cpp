#include "game/ui/controls.hpp"

namespace game {

namespace {
using G = ControlGroup;
using C = Control;
constexpr int NO_MOUSE = -1;
// clang-format off
constexpr std::array<ControlBinding, CONTROL_COUNT> TABLE{{
    {C::MoveForward,  G::Movement, {key::W},                                   NO_MOUSE,        "W A S D",          "Laufen (zur Kamera)",       "WASD LAUFEN"},
    {C::MoveBack,     G::Movement, {key::S},                                   NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::MoveLeft,     G::Movement, {key::A},                                   NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::MoveRight,    G::Movement, {key::D},                                   NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::Sprint,       G::Movement, {key::LEFT_SHIFT, key::RIGHT_SHIFT},        NO_MOUSE,        "SHIFT",            "Sprinten",                  "SHIFT SPRINT"},
    {C::Jump,         G::Movement, {key::SPACE},                               NO_MOUSE,        "LEERTASTE",        "Springen / Dampfschub (halten)", "LEERTASTE SPRINGEN / SCHUB"},
    {C::Dodge,        G::Movement, {key::V},                                   NO_MOUSE,        "V",                "Ausweichsprint (Energie)",  "V AUSWEICHEN"},
    {C::Attack,       G::Combat,   {key::J},                                   key::MOUSE_LEFT, "LMB / J",          "Grundangriff (halten: Combo)", "LMB ANGRIFF"},
    {C::Skills,       G::Combat,   {key::NUM_1, key::NUM_2, key::NUM_3, key::NUM_4, key::NUM_5}, NO_MOUSE, "1 - 5", "Klassenfaehigkeiten (wohin du zielst)", "1-5 FAEHIGKEITEN"},
    {C::ToggleWeapon, G::Combat,   {key::Z, key::Y},                           NO_MOUSE,        "Z / Y",            "Waffe ziehen / wegstecken", "Z WAFFE"},
    {C::Interact,     G::Combat,   {key::E},                                   NO_MOUSE,        "E",                "Tuer / Lift / Lohnkiste",   nullptr},
    {C::LockOn,       G::Camera,   {},                                         key::MOUSE_RIGHT,"RMB HALTEN",       "Ziel aufschalten (loslassen: freie Kamera)", "RMB ZIEL"},
    {C::TurnLeft,     G::Camera,   {key::LEFT},                                NO_MOUSE,        "PFEIL LINKS/RECHTS","Kamera drehen",            nullptr},
    {C::TurnRight,    G::Camera,   {key::RIGHT},                               NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::Zoom,         G::Camera,   {},                                         NO_MOUSE,        "MAUSRAD",          "Zoom",                      nullptr},  // read via consumeWheel
    {C::PartyPanel,   G::Party,    {key::P},                                   NO_MOUSE,        "P",                "Gruppenfenster",            "P GRUPPE"},
    {C::PartyFill,    G::Party,    {key::F},                                   NO_MOUSE,        "F (FENSTER OFFEN)", "Mit Bots auffuellen",      nullptr},
    {C::PartyRemove,  G::Party,    {key::X},                                   NO_MOUSE,        "X (FENSTER OFFEN)", "Bot entfernen",            nullptr},
    {C::MinimapNorth, G::Party,    {key::N},                                   NO_MOUSE,        "N",                "Kleine Karte nordwaerts/mitdrehen", nullptr},
    {C::DistrictMap,  G::Party,    {key::M},                                   NO_MOUSE,        "M",                "Bezirkskarte mit Ereignissen", "M KARTE"},
    {C::WorldPanel,   G::Party,    {key::O},                                   NO_MOUSE,        "O",                "Lage in allen Bezirken",    "O WELTLAGE"},
    {C::Mute,         G::Sound,    {key::L},                                   NO_MOUSE,        "L",                "Ton an / aus",              "L TON"},
    {C::VolumeUp,     G::Sound,    {key::EQUAL, key::RIGHT_BRACKET, key::KP_ADD}, NO_MOUSE,     "+ / -",            "Lauter / leiser",           "+/- LAUTSTAERKE"},
    {C::VolumeDown,   G::Sound,    {key::MINUS, key::SLASH, key::KP_SUBTRACT}, NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::Menu,         G::Menu,     {key::ESCAPE},                              NO_MOUSE,        "ESC",              "Menue auf / zurueck / zu",  "ESC MENUE"},
    {C::HeroMenu,     G::Menu,     {key::C},                                   NO_MOUSE,        "C",                "Heldenmenue (Ruestung)",    "C HELD"},
    {C::HeroClear,    G::Menu,     {key::X, key::DELETE_KEY},                  NO_MOUSE,        "X / ENTF",         "Im Heldenmenue: Platz leeren", nullptr},
    {C::HeroPage,     G::Menu,     {key::TAB},                                 NO_MOUSE,        "TAB",              "Heldenmenue: Ausruestung / Aussehen", nullptr},
    {C::HeroTurn,     G::Menu,     {key::Q, key::E},                           NO_MOUSE,        "Q / E",            "Aussehen: Figur drehen",    nullptr},
    {C::HeroZoom,     G::Menu,     {key::R, key::F},                           NO_MOUSE,        "R / F",            "Aussehen: Kamera heran / zurueck", nullptr},
    {C::Evolution,    G::Menu,     {key::K},                                   NO_MOUSE,        "K",                "Werkstatt der Faehigkeiten", "K WERKSTATT"},
    {C::EvolutionApply, G::Menu,   {key::R},                                   NO_MOUSE,        "R / Q / X",        "Werkstatt: einbauen / verwerfen / zuruecksetzen", nullptr},
    {C::EvolutionUndo, G::Menu,    {key::Q},                                   NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::EvolutionReset, G::Menu,   {key::X},                                   NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::EvolutionNext, G::Menu,    {key::TAB},                                 NO_MOUSE,        "TAB / 1 - 5",      "Werkstatt: Faehigkeit waehlen", nullptr},
    {C::Legendary,    G::Menu,     {key::I},                                   NO_MOUSE,        "I",                "Legendaere Ausruestung der Weltbosse", "I LEGENDEN"},
    {C::MenuUp,       G::Menu,     {key::UP, key::W},                          NO_MOUSE,        "PFEILE / WASD",    "Im Menue waehlen",          nullptr},
    {C::MenuDown,     G::Menu,     {key::DOWN, key::S},                        NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::MenuLeft,     G::Menu,     {key::LEFT, key::A},                        NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::MenuRight,    G::Menu,     {key::RIGHT, key::D},                       NO_MOUSE,        nullptr,            "",                          nullptr},
    {C::MenuConfirm,  G::Menu,     {key::ENTER, key::KP_ENTER},                NO_MOUSE,        "ENTER / KLICK",    "Im Menue bestaetigen",      nullptr},
    {C::Hud,          G::Display,  {key::F1},                                  NO_MOUSE,        "F1",               "HUD an / aus",              nullptr},
    {C::Quality,      G::Display,  {key::F2},                                  NO_MOUSE,        "F2",               "Qualitaetsstufe",           nullptr},
    {C::Profiler,     G::Display,  {key::F3},                                  NO_MOUSE,        "F3",               "Profiler",                  "F3 PROFILER"},
    {C::Shadows,      G::Display,  {key::F5},                                  NO_MOUSE,        "F5",               "Schatten",                  nullptr},
    {C::Ssao,         G::Display,  {key::F6},                                  NO_MOUSE,        "F6",               "SSAO",                      nullptr},
    {C::Bloom,        G::Display,  {key::F7},                                  NO_MOUSE,        "F7",               "Bloom",                     nullptr},
    {C::Fxaa,         G::Display,  {key::F8},                                  NO_MOUSE,        "F8",               "FXAA",                      nullptr},
    {C::Grass,        G::Display,  {key::F9},                                  NO_MOUSE,        "F9",               "Gras",                      nullptr},
    {C::Vegetation,   G::Display,  {key::F10},                                 NO_MOUSE,        "F10",              "Vegetation",                nullptr},
    {C::Style,        G::Display,  {key::F4},                                  NO_MOUSE,        "F4",               "Bildstil wechseln (A-D)",   nullptr},
    {C::Fullscreen,   G::Display,  {key::F11},                                 NO_MOUSE,        "F11",              "Vollbild",                  nullptr},
    {C::TimeLapse,    G::Display,  {key::T},                                   NO_MOUSE,        "T",                "Zeitraffer",                nullptr},
}};
// clang-format on

constexpr bool inOrder() {
    for (int i = 0; i < CONTROL_COUNT; ++i)
        if (int(TABLE[size_t(i)].id) != i) return false;
    return true;
}
static_assert(inOrder(), "controls table: one row per Control, in enum order");
}  // namespace

const std::array<ControlBinding, CONTROL_COUNT>& controlBindings() { return TABLE; }

const char* controlGroupName(ControlGroup g) {
    switch (g) {
        case ControlGroup::Movement: return "BEWEGUNG";
        case ControlGroup::Combat: return "KAMPF";
        case ControlGroup::Camera: return "KAMERA";
        case ControlGroup::Party: return "GRUPPE UND KARTE";
        case ControlGroup::Sound: return "TON";
        case ControlGroup::Menu: return "MENUE";
        case ControlGroup::Display: return "ANZEIGE";
        case ControlGroup::Count: break;
    }
    return "";
}

std::string controlHintLine() {
    std::string out;
    // the menu key first: it leads to everything else
    const ControlBinding& menu = controlBinding(Control::Menu);
    if (menu.hint) out = menu.hint;
    for (const ControlBinding& b : TABLE) {
        if (!b.hint || b.id == Control::Menu) continue;
        if (!out.empty()) out += " \xC2\xB7 ";  // middle dot
        out += b.hint;
    }
    return out;
}

}  // namespace game
