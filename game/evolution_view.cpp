#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <optional>
#include <string>
#include <utility>

#include "game/content/skill_icons.hpp"
#include "game/game.hpp"
#include "game/sim/ability_composer.hpp"
#include "game/ui/brass_kit.hpp"
#include "game/ui/control_input.hpp"

namespace game {
using namespace mm;
using namespace hud::brass;

namespace {
constexpr std::array<const char*, EVOLUTION_RANKS> NUMERALS{"I", "II", "III"};
constexpr float GEAR_SPEED = 0.18f, BREATH_SPEED = 3.0f;

constexpr float ROOM_HALF = 22.0f, ROOM_HEIGHT = 9.0f, ROOM_GRID = 2.0f;  // holds the farthest preview camera
constexpr float PREVIEW_AHEAD = 3.0f, PREVIEW_FOCUS_HEIGHT = 0.9f, PREVIEW_PITCH = 0.42f, PREVIEW_FOV = 0.8f;
constexpr float PREVIEW_NEAREST = 7.0f, PREVIEW_FARTHEST = 18.0f, PREVIEW_ZOOM_STEP = 0.7f, PREVIEW_ASIDE = -1.8f;
constexpr float PREVIEW_FOLLOW = 4.0f, FIELD_ROOM = 3.2f;
constexpr float LONGEST_ARENA_STEP = 1.0f / 30;

constexpr std::array<std::pair<Control, EvolutionKey>, 9> EVOLUTION_KEYS{{{Control::MenuUp, EvolutionKey::Up},
                                                                          {Control::MenuDown, EvolutionKey::Down},
                                                                          {Control::MenuLeft, EvolutionKey::Left},
                                                                          {Control::MenuRight, EvolutionKey::Right},
                                                                          {Control::MenuConfirm, EvolutionKey::Confirm},
                                                                          {Control::EvolutionApply, EvolutionKey::Apply},
                                                                          {Control::EvolutionUndo, EvolutionKey::Undo},
                                                                          {Control::EvolutionReset, EvolutionKey::Reset},
                                                                          {Control::EvolutionNext, EvolutionKey::Next}}};

std::string buildText(const AbilityBuild& build, bool tiered) {
    if (tiered) return std::to_string(build.invested()) + " von " + std::to_string(EVOLUTION_RINGS) + " Ebenen";
    int rank = 0;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) rank = std::max(rank, build.rank(d));
    return (rank > 0 ? "Rang " + std::to_string(rank) + ", " : std::string()) + std::to_string(build.invested()) + " Knoten";
}

std::string decimal(float value) {
    char text[24];
    std::snprintf(text, sizeof text, std::abs(value - std::round(value)) < 0.05f ? "%.0f" : "%.1f", double(value));
    std::string out = text;
    std::replace(out.begin(), out.end(), '.', ',');
    return out;
}

const char* stateText(NodeState state) {
    switch (state) {
        case NodeState::Owned: return "EINGEBAUT";
        case NodeState::Planned: return "GEPLANT";
        case NodeState::Open: return "BEREIT";
        case NodeState::Unaffordable: return "PUNKTE FEHLEN";
        case NodeState::Swap: return "TAUSCHEN";
        case NodeState::Locked: return "ENTFERNT";
    }
    return "";
}

uint32_t stateColour(NodeState state) {
    switch (state) {
        case NodeState::Owned: return hud::GOLD;
        case NodeState::Planned: return hud::GOOD;
        case NodeState::Open:
        case NodeState::Swap: return hud::TEXT;
        case NodeState::Unaffordable: return hud::HOSTILE;
        case NodeState::Locked: return hud::FAINT;
    }
    return hud::TEXT;
}

struct PipeEnd {
    float x, y;
};

void drawLink(const hud::Kit& K, PipeEnd from, PipeEnd to, uint32_t colour, float width) {
    const float dx = to.x - from.x, dy = to.y - from.y, length = std::sqrt(dx * dx + dy * dy);
    const float cx = (from.x + to.x) / 2, cy = (from.y + to.y) / 2;
    K.b.shape(cx - width / 2, cy - length / 2, width, length, ShapeStyle{colour, 0, width / 2, 0, 1}, std::atan2(dx, -dy));
}

float energyOf(NodeState state, float time) {
    if (state == NodeState::Owned) return 1;
    return state == NodeState::Planned ? 0.55f + 0.25f * std::sin(time * BREATH_SPEED) : 0;
}

void drawNode(const hud::Kit& K, const HeroBox& box, const char* label, int cost, uint32_t energy, NodeState state, bool focused, float time) {
    const float x = box.x + box.w / 2, y = box.y + box.h / 2, size = box.w, u = K.u;
    const float power = energyOf(state, time);
    if (power > 0) drawGlow(K, x, y, size * 1.15f, hud::withAlpha(energy, 0.4f * power), 14 * u);
    if (focused) {
        drawGlow(K, x, y, size * 1.2f, hud::withAlpha(hud::GOLD, 0.55f), 12 * u);
        drawGear(K, x, y, size * 1.12f, 12, time * GEAR_SPEED * 2, BRASS_LIGHT);
    }
    const bool reachable = state != NodeState::Locked;
    drawDisc(K, x, y, size, reachable ? BRASS : packColor(74, 66, 56), BRASS_DARK, std::max(1.0f, 1.5f * u), 0.6f);
    drawDisc(K, x, y, size * 0.76f, WELL, reachable ? BRASS_LIGHT : packColor(110, 100, 86), std::max(1.0f, u));
    if (power > 0) drawDisc(K, x, y, size * 0.66f, hud::withAlpha(energy, 0.25f + 0.55f * power), 0, 0, 0.5f);
    else if (state == NodeState::Open) drawDisc(K, x, y, size * 0.66f, hud::withAlpha(energy, 0.18f + 0.1f * std::sin(time * BREATH_SPEED)));
    K.text(label, x, y, K.title(size / u * 0.36f, power > 0.5f ? packColor(255, 252, 240) : reachable ? hud::TEXT : hud::FAINT).at(Align::Center, VAlign::Middle));
    if (state == NodeState::Owned) return;
    const float badge = size * 0.36f, bx = x + size * 0.36f, by = y + size * 0.36f;
    drawDisc(K, bx, by, badge, WELL, state == NodeState::Unaffordable ? hud::HOSTILE : BRASS_LIGHT, std::max(1.0f, u));
    K.text(std::to_string(cost), bx, by, K.number(badge / u * 0.62f, stateColour(state)).at(Align::Center, VAlign::Middle));
}

std::string titleOfNode(const AbilityDefinition& ability, int node) {
    const EvolutionDefinition& direction = ability.directions[size_t(directionOfNode(node))];
    const std::string path = direction.name + "  \xC2\xB7  ";
    if (direction.tiered) return "EBENE " + std::to_string(ringOfNode(node) + 1) + "  \xC2\xB7  " + direction.ways[size_t(spokeOfNode(node) % SPOKES_PER_DIRECTION)].name;
    return isRankNode(node) ? path + "RANG " + NUMERALS[size_t(rankOfNode(node) - 1)] : isEffectNode(node) ? path + "EFFEKT" : path + "RING " + std::to_string(ringOfNode(node) + 1);
}

std::string aboutNode(const AbilityDefinition& ability, int node) {
    const EvolutionDefinition& direction = ability.directions[size_t(directionOfNode(node))];
    if (direction.tiered) return direction.ways[size_t(spokeOfNode(node) % SPOKES_PER_DIRECTION)].text + " Auf jeder Ebene waehlst du eine von drei Moeglichkeiten und darfst die Richtungen mischen.";
    if (isRankNode(node)) return direction.text;
    if (isEffectNode(node)) return "Knoten mit eigener Wirkung. Jeder Nachbarknoten dieses Pfads fuehrt hierher.";
    return "Verstaerkt, was der Pfad kann. Jeder Nachbarknoten dieses Pfads fuehrt hierher.";
}

std::string requirementText(const AbilityDefinition& ability, EvolutionNode node, NodeState state, int price, int pointsLeft, int routeNodes) {
    if (state == NodeState::Locked) {
        std::string text = "Noch nicht erreichbar. Klicke, um den guenstigsten Weg zu planen: " + std::to_string(routeNodes) + " Knoten, " + std::to_string(price) + " Punkte.";
        if (const int needed = ability.requiredRank(node.index); needed >= 0) text += " Fuehrt ueber " + ability.node(needed).name + ".";
        return text;
    }
    const int missing = price - pointsLeft;
    if (state == NodeState::Unaffordable) return missing == 1 ? "Dir fehlt noch 1 Punkt. Mit jeder Stufe bekommst du neue." : "Dir fehlen noch " + std::to_string(missing) + " Punkte. Mit jeder Stufe bekommst du neue.";
    if (state == NodeState::Planned) return "Eingeplant. Mit R einbauen, mit einem Klick zuruecknehmen.";
    if (state == NodeState::Swap) return "Auf dieser Ebene ist schon etwas gewaehlt. Ein Klick tauscht es kostenlos aus, die Ebenen darueber bleiben.";
    if (state == NodeState::Open) return "Mit Klick oder Enter einplanen.";
    return "Verbessert diese Faehigkeit. Der Heldenwert gilt immer und ueberall.";
}

std::string changeText(const char* what, float before, float after, const char* unit) {
    if (std::abs(before - after) < 0.05f) return std::string(what) + " " + decimal(after) + unit;
    return std::string(what) + " " + decimal(before) + " -> " + decimal(after) + unit;
}

bool holds(const std::vector<std::string>& lines, const std::string& line) { return std::find(lines.begin(), lines.end(), line) != lines.end(); }
}  // namespace

WorldSim& Game::shownSim() { return arena_ ? arena_->sim() : *sim_; }
const WorldSim& Game::shownSim() const { return arena_ ? arena_->sim() : *sim_; }

void Game::changeStage(std::unique_ptr<TrainingArena> arena) {
    arena_ = std::move(arena);
    renderer_->invalidateShadows();
    actorFx_.clear();
    liveEffects_.clear();
    bolts_.clear(), meetings_.clear(), greatBlasts_.clear();
    flourishes_.clear();
    sparks_.clear();
    texts_.clear();
    trails_.clear();
}

/** The showcase room: an empty hall without a roof on level ground, its floor ruled every two metres. */
void Game::addShowcaseRoom() {
    renderer_->markers.clear();
    const Vec3 middle{arenaPlace_.at.x, arena_->floor(), arenaPlace_.at.y};
    const Vec3 stone = srgb(0.36f, 0.35f, 0.34f), wall = srgb(0.29f, 0.30f, 0.33f), line = srgb(0.24f, 0.23f, 0.22f), brass = srgb(0.62f, 0.46f, 0.24f);
    constexpr float SLAB = 0.5f, LINE = 0.05f, LINE_HEIGHT = 0.008f, STRIP = 0.35f;
    const float side = 2 * ROOM_HALF;
    addProp(boxMesh_, middle - Vec3{0, SLAB, 0}, {side, SLAB, side}, 0, stone, PLAIN_MATERIAL, 0, 1, 0.85f, 0);
    for (float at = -ROOM_HALF + ROOM_GRID; at < ROOM_HALF; at += ROOM_GRID) {
        addProp(boxMesh_, middle + Vec3{at, 0, 0}, {LINE, LINE_HEIGHT, side}, 0, line, PLAIN_MATERIAL, 0, 1, 0.9f, 0);
        addProp(boxMesh_, middle + Vec3{0, 0, at}, {side, LINE_HEIGHT, LINE}, 0, line, PLAIN_MATERIAL, 0, 1, 0.9f, 0);
    }
    for (int k = 0; k < 4; ++k) {
        const float yaw = float(k) * PI / 2;
        const Vec3 out{std::sin(yaw), 0, std::cos(yaw)};
        addProp(boxMesh_, middle + out * (ROOM_HALF + SLAB / 2), {side, ROOM_HEIGHT, SLAB}, yaw, wall, PLAIN_MATERIAL, 0, 2, 0.9f, 0);
        addProp(boxMesh_, middle + out * (ROOM_HALF - 0.04f), {side, STRIP, 0.08f}, yaw, brass, PLAIN_MATERIAL, 0, 3, 0.6f, 0);
    }
}

void Game::openEvolution() {
    const Actor& p = sim_->player();
    partyPanel_ = false;
    evolutionMenu_.open(p.cls);
    if (const int walked = sim_->progress().evolution.path(p.cls); walked != NO_PATH) evolutionMenu_.showPath(walked);
    evolutionHp_ = p.hp;
    if (sim_->run().active) return;
    TrainingPlace place;
    place.lone = true;
    changeStage(std::make_unique<TrainingArena>(showcaseGround_, [](float, float, float, std::vector<Collider>&) {}, p.cls, lookSex(p.look), place));
    arenaPlace_ = place;
    previewFocus_ = arena_->performer().anim.pos;
    rehearsed_ = {-1, {}};
    showPlannedAbility();
}

void Game::closeEvolution() {
    evolutionMenu_.close();
    changeStage(nullptr);
    camFocus_ = sim_->player().anim.pos;
}

void Game::showPlannedAbility() {
    if (!arena_) return;
    const std::pair<int, AbilityBuild> wanted{evolutionMenu_.slot(), evolutionMenu_.previewed(sim_->progress().evolution)};
    if (wanted == rehearsed_) return;
    rehearsed_ = wanted;
    arena_->start(wanted.first, wanted.second);
}

void Game::askForEvolution(const std::vector<EvolutionRequest>& requests) {
    constexpr float UNLOCK_GAIN = 0.7f;
    bool granted = false;
    for (const EvolutionRequest& request : requests) {
        const EvolutionAnswer answer = sim_->requestEvolution(request);
        const bool turned = request.kind == EvolutionRequest::Kind::ChoosePath && answer == EvolutionAnswer::Granted;
        evolutionMenu_.say(turned ? std::string("Das ist jetzt dein Pfad: ") + classThemeName(int(request.cls), request.node) : evolutionAnswerText(answer));
        if (answer != EvolutionAnswer::Granted) break;
        granted = true;
    }
    if (granted) playInterface(Sfx::UiUnlock, UNLOCK_GAIN);
    if (!requests.empty()) storeSave();
}

bool Game::updateEvolution(Input& in) {
    if (menu_.open() || heroMenu_.isOpen() || legendaryMenu_.isOpen()) return false;
    const bool toggled = pressed(in, Control::Evolution);
    if (!evolutionMenu_.isOpen()) {
        if (toggled && sim_->player().alive()) openEvolution();
        return evolutionMenu_.isOpen();
    }
    const Actor& p = sim_->player();
    const bool attacked = p.hp < evolutionHp_ - 0.5f;
    evolutionHp_ = p.hp;
    if (toggled || attacked || !p.alive() || p.cls != evolutionMenu_.cls() || pressed(in, Control::Menu)) {
        closeEvolution();
        return true;
    }
    const EvolutionProgress& progress = sim_->progress().evolution;
    const int level = sim_->progress().level;
    for (const auto& [control, key] : EVOLUTION_KEYS)
        if (pressed(in, control)) {
            askForEvolution(evolutionMenu_.press(key, progress, level));
            evolutionMenu_.showFocus(shownEvolutionLayout());
        }
    for (int k = 0; k < SKILL_SLOTS; ++k)
        if (in.wasPressed(controlBinding(Control::Skills).keys[size_t(k)])) evolutionMenu_.selectSlot(k);
    readEvolutionMouse(in);
    showPlannedAbility();
    return true;
}

EvolutionLayout Game::shownEvolutionLayout() const {
    return evolutionLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2, evolutionMenu_.view(), evolutionMenu_.ability().paths, evolutionMenu_.path(), evolutionMenu_.tiered());
}

void Game::readEvolutionMouse(Input& in) {
    const float ratio = float(window_.pixelRatio()), x = float(in.mouseX) * ratio, y = float(in.mouseY) * ratio;
    const float wheel = float(in.consumeWheel());
    const bool overWeb = !window_.mouseCaptured() && shownEvolutionLayout().web.contains(x, y);
    if (overWeb && wheel != 0) evolutionMenu_.zoomWeb(wheel, x, y, shownEvolutionLayout());
    else previewDistance_ = std::clamp(previewDistance_ - wheel * PREVIEW_ZOOM_STEP, PREVIEW_NEAREST, PREVIEW_FARTHEST);
    if (window_.mouseCaptured()) return;
    const bool moved = std::abs(x - lastPointerX_) + std::abs(y - lastPointerY_) > 0.5f, clicked = in.mousePressed(key::MOUSE_LEFT);
    if (moved || clicked) evolutionMouseX_ = x, evolutionMouseY_ = y;
    lastPointerX_ = x, lastPointerY_ = y;
    const EvolutionLayout L = shownEvolutionLayout();
    const EvolutionProgress& progress = sim_->progress().evolution;
    if (clicked && overWeb) evolutionMenu_.grabWeb(x, y);
    evolutionMenu_.dragWeb(x, y, L);
    if (const auto node = L.nodeAt(x, y); node && moved && !evolutionMenu_.dragsWeb()) evolutionMenu_.focusOn(*node);
    if (evolutionMenu_.holdsWeb() && !in.mouseDown(key::MOUSE_LEFT))
        if (const auto point = evolutionMenu_.releaseWeb())
            if (const auto node = L.nodeAt(point->x, point->y)) evolutionMenu_.toggle(*node, progress, sim_->progress().level);
    if (!clicked) return;
    if (const int tab = L.tabAt(x, y); tab >= 0) evolutionMenu_.selectSlot(tab);
    if (const int path = L.pathAt(x, y); path >= 0) evolutionMenu_.showPath(path);
    if (const EvolutionButton* button = L.buttonAt(x, y)) askForEvolution(evolutionMenu_.press(button->action, progress, sim_->progress().level));
}

void Game::pointAtNode(EvolutionNode node) {
    evolutionMenu_.focusOn(node);
    const HeroBox box = shownEvolutionLayout().nodes[size_t(node.index)];
    evolutionMouseX_ = box.x + box.w / 2, evolutionMouseY_ = box.y + box.h / 2;
}

void Game::updateArena(float dt) {
    if (arena_) dressForAnimation(arena_->sim()), arena_->update(std::min(dt, LONGEST_ARENA_STEP));
}

void Game::aimPreviewCamera(float dt) {
    const Vec2 facing{std::sin(arenaPlace_.yaw), std::cos(arenaPlace_.yaw)};
    const Vec3 middle = Vec3{arenaPlace_.at.x + facing.x * PREVIEW_AHEAD, arena_->floor(), arenaPlace_.at.y + facing.y * PREVIEW_AHEAD};
    Vec3 wanted = (middle + arena_->performer().anim.pos) * 0.5f + Vec3{0, PREVIEW_FOCUS_HEIGHT, 0};
    float room = 0;
    for (const AbilityZone& zone : arena_->sim().zones())
        if (zone.kind == ZoneKind::Charged) room = FIELD_ROOM * zoneDef(abilityDef(zone.ability, zone.build), zone.part).radius, wanted = zone.pos + Vec3{0, PREVIEW_FOCUS_HEIGHT, 0};
    constexpr float NEAR_BY = 6.0f, ROOM_PER_METRE = 1.9f;
    if (const float strays = length(arena_->performer().anim.pos - middle); strays > NEAR_BY) room = std::max(room, PREVIEW_NEAREST + ROOM_PER_METRE * (strays - NEAR_BY));
    previewRoom_ += (room - previewRoom_) * (1.0f - std::exp(-dt * PREVIEW_FOLLOW));
    previewFocus_ = previewFocus_ + (wanted - previewFocus_) * (1.0f - std::exp(-dt * PREVIEW_FOLLOW));

    const float yaw = arenaPlace_.yaw + PREVIEW_ASIDE, distance = std::max(previewDistance_, previewRoom_);
    const Vec3 back{std::sin(yaw) * std::cos(PREVIEW_PITCH), std::sin(PREVIEW_PITCH), std::cos(yaw) * std::cos(PREVIEW_PITCH)};
    const int w = window_.framebufferWidth(), h = window_.framebufferHeight();
    const HeroBox view = evolutionLayout(w, h, hudScale() / 2).preview;
    const float halfHeight = distance * std::tan(PREVIEW_FOV / 2), metresPerPixel = 2 * halfHeight / float(h);
    const Vec3 right = normalize(cross(back * -1.0f, {0, 1, 0})), up = cross(back, right);
    const float asidePixels = view.x + view.w / 2 - float(w) / 2, belowPixels = view.y + view.h / 2 - float(h) / 2;
    const Vec3 shift = right * (-asidePixels * metresPerPixel) + up * (belowPixels * metresPerPixel);
    camera_.target = previewFocus_ + shift;
    camera_.eye = camera_.target + back * distance;
    camera_.fovY = PREVIEW_FOV;
}

void Game::drawPathTabs(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u;
    const AbilityDefinition& ability = evolutionMenu_.ability();
    const int walked = sim_->progress().evolution.path(evolutionMenu_.cls());
    for (int d = 0; d < ability.paths; ++d) {
        const HeroBox& tab = L.paths[size_t(d)];
        const bool shown = d == evolutionMenu_.path(), own = d == walked, hovered = tab.contains(evolutionMouseX_, evolutionMouseY_);
        const uint32_t tint = packed(ability.directions[size_t(d)].colour);
        if (own) K.glow(tab.x, tab.y, tab.w, tab.h, hud::withAlpha(tint, 0.6f), 8 * u);
        K.b.shape(tab.x, tab.y, tab.w, tab.h, ShapeStyle{hud::mix(WELL, tint, own ? 0.45f : shown || hovered ? 0.25f : 0.08f), shown ? hud::GOLD : own ? tint : BRASS_DARK, 6 * u, (shown ? 2.0f : 1.2f) * u});
        const char* name = classThemeName(ability.classIndex, d);
        K.text(name, tab.x + tab.w / 2, tab.y + tab.h / 2, K.font.fit(name, K.label(12, shown || own ? hud::TEXT : hud::DIM), tab.w - 8 * u, 8 * u).at(Align::Center, VAlign::Middle));
    }
}

void Game::drawAboutPath(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u;
    const ClassId cls = evolutionMenu_.cls();
    const int path = evolutionMenu_.path(), walked = sim_->progress().evolution.path(cls);
    const BasicAttack& attack = basicAttack(classDef(cls).attackStyle, path + 1);
    const MoveForm& moves = abilityLibrary().moves[size_t(cls)][size_t(path + 1)];
    const uint32_t tint = hud::mix(packed(evolutionMenu_.ability().directions[size_t(path)].colour), hud::TEXT, 0.35f);
    TextColumn about{K, L.about.x, L.about.y, L.about.w - 10 * u, L.about.y + L.about.h};
    about.heading(walked == path ? "DEIN PFAD" : walked == NO_PATH ? "NOCH KEIN PFAD GEWAEHLT" : "EIN ANDERER PFAD", walked == path ? hud::GOLD : hud::DIM);
    about.line(classThemeName(int(cls), path), tint, 23);
    about.gap(8);
    const auto tell = [&](const char* what, const std::string& name, const std::string& text) {
        about.heading(what);
        about.line(name, hud::TEXT, 17);
        about.line(text, hud::DIM, 14);
        about.gap(10);
    };
    tell("GRUNDANGRIFF", attack.name, attack.text);
    tell("AUSWEICHEN", moves.dodge.name, moves.dodge.text);
    tell("FLIEGEN", moves.flight.name, moves.flight.text);
    about.line("Dein Held geht immer einen Pfad. Ausserhalb des Kampfs kannst du jederzeit wechseln, dein Ausbau bleibt auf jedem Pfad erhalten.", hud::FAINT, 13);
}

void Game::drawEvolutionPaths(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u;
    const EvolutionProgress& progress = sim_->progress().evolution;
    const AbilityDefinition& ability = evolutionMenu_.ability();
    const AbilityBuild build = evolutionMenu_.planned(progress), route = evolutionMenu_.routeTo(evolutionMenu_.focus(), progress);
    const auto middle = [&](int node) { return PipeEnd{L.nodes[size_t(node)].x + L.nodes[size_t(node)].w / 2, L.nodes[size_t(node)].y + L.nodes[size_t(node)].h / 2}; };
    const auto join = [&](int from, int to) {
        const PipeEnd a = middle(from), b = middle(to);
        if (build.has(from) && build.has(to)) {
            drawLink(K, a, b, hud::withAlpha(packed(ability.nodeColour(to)), 0.35f), 9 * u);
            drawLink(K, a, b, packed(ability.nodeColour(to)), 3.5f * u);
        } else if (route.has(from) && route.has(to)) {
            drawLink(K, a, b, hud::withAlpha(hud::GOLD, 0.8f), 2.5f * u);
        } else {
            drawLink(K, a, b, hud::withAlpha(BRASS, 0.35f), 1.5f * u);
        }
    };
    const int path = evolutionMenu_.path();
    if (evolutionMenu_.tiered()) {
        const int first = path * SPOKES_PER_DIRECTION;
        for (int spoke = first; spoke < first + SPOKES_PER_DIRECTION; ++spoke) {
            const int entry = webNode(spoke, 0);
            drawLink(K, {L.centreX, L.coreY}, middle(entry), build.has(entry) ? packed(ability.nodeColour(entry)) : hud::withAlpha(BRASS, 0.45f), (build.has(entry) ? 4 : 2) * u);
            for (int ring = 0; ring + 1 < EVOLUTION_RINGS; ++ring)
                for (int above = first; above < first + SPOKES_PER_DIRECTION; ++above) {
                    const int from = webNode(spoke, ring), to = webNode(above, ring + 1), taken = ability.chosenOnTier(build, from);
                    if (from == taken || (taken < 0 && spoke == above) || (route.has(from) && route.has(to))) join(from, to);
                }
        }
        return;
    }
    for (int node = path * NODES_PER_DIRECTION; node < (path + 1) * NODES_PER_DIRECTION; ++node) {
        if (AbilityDefinition::adjacent(node, node + EVOLUTION_RINGS)) join(node, node + EVOLUTION_RINGS);
        if (ringOfNode(node) + 1 < EVOLUTION_RINGS) join(node, node + 1);
    }
    const int entry = entryNode(path);
    drawLink(K, {L.centreX, L.coreY}, middle(entry), build.has(entry) ? packed(ability.directions[size_t(path)].colour) : hud::withAlpha(BRASS, 0.6f), 4 * u);
}

void Game::drawEvolutionNodes(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u, time = evolutionTime_;
    const EvolutionProgress& progress = sim_->progress().evolution;
    const int level = sim_->progress().level;
    const AbilityDefinition& ability = evolutionMenu_.ability();
    const AbilityBuild build = evolutionMenu_.planned(progress);
    for (int n = evolutionMenu_.path() * NODES_PER_DIRECTION; n < (evolutionMenu_.path() + 1) * NODES_PER_DIRECTION; ++n) {
        const HeroBox& box = L.nodes[size_t(n)];
        const float x = box.x + box.w / 2, y = box.y + box.h / 2;
        const uint32_t energy = packed(ability.nodeColour(n));
        const bool focused = n == evolutionMenu_.focus().index;
        const bool owned = evolutionMenu_.owned(progress).has(n), planned = !owned && build.has(n);
        if (evolutionMenu_.tiered()) {
            constexpr float NAME_WIDTH = 132, NAME_BELOW = 8;
            const std::string& name = ability.node(n).name;
            const uint32_t ink = focused ? hud::GOLD : owned || planned ? hud::TEXT : hud::DIM;
            K.text(name, x, box.y + box.h + NAME_BELOW * L.scale, K.font.fit(name, K.label(11 * L.scale / u, ink), NAME_WIDTH * L.scale, 7 * u).at(Align::Center, VAlign::Middle));
        }
        if (ability.isKey(n)) {
            drawNode(K, box, NUMERALS[size_t(ability.keyNumber(n) - 1)], skillPoints().nodeCost(ability, n), energy, evolutionMenu_.state({n}, progress, level), focused, time);
            continue;
        }
        if (focused) drawGlow(K, x, y, box.w * 2.0f, hud::withAlpha(hud::GOLD, 0.8f), 8 * u);
        const bool open = !owned && !planned && (ability.opens(build, n) || ability.swaps(build, n));
        const float breath = planned ? 0.65f + 0.3f * std::sin(time * BREATH_SPEED) : 1.0f;
        if (owned || planned) drawGlow(K, x, y, box.w * 1.5f, hud::withAlpha(energy, 0.45f * breath), 7 * u);
        const uint32_t fill = owned || planned ? hud::withAlpha(energy, breath) : hud::mix(WELL, energy, open ? 0.3f : 0.1f);
        const uint32_t rim = focused ? hud::GOLD : open ? BRASS_LIGHT : BRASS_DARK;
        if (ability.isAnswer(n)) K.diamond(x, y, box.w * 1.1f, fill, rim);
        else drawDisc(K, x, y, box.w * 0.82f, fill, rim, std::max(1.0f, 1.3f * u));
        K.icon(statIcon(ability.node(n).boosts.front().stat), x, y, box.w * 0.55f, owned || planned ? packColor(255, 252, 240) : open ? hud::TEXT : hud::DIM);
    }
}

void Game::drawEvolutionTree(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u, time = evolutionTime_;
    const EvolutionProgress& progress = sim_->progress().evolution;
    const int level = sim_->progress().level;
    const AbilityDefinition& ability = evolutionMenu_.ability();
    const HeroBox& box = L.tree;
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{WINDOW, 0, 8 * u, 0, 1, 0.7f});
    drawEngravedFrame(K, box);
    const float left = box.x + 26 * u, rightEdge = box.x + box.w - 26 * u;
    K.text(std::string("WERKSTATT  \xC2\xB7  ") + classIdentityName(ability.classIndex), left, box.y + 24 * u, K.label(12, hud::GOLD_DEEP));
    K.text(ability.name, left, box.y + 41 * u, K.title(28));
    const int freePoints = evolutionMenu_.pointsLeft(progress, level);
    K.text(std::to_string(freePoints), rightEdge, box.y + 20 * u, K.title(34, freePoints > 0 ? hud::GOLD : hud::DIM).at(Align::Right));
    K.text("PUNKTE FREI VON " + std::to_string(skillPoints().budget(level)), rightEdge, box.y + 60 * u, K.label(11, hud::DIM).at(Align::Right));

    for (int k = 0; k < SKILL_SLOTS; ++k) {
        const HeroBox& tab = L.tabs[size_t(k)];
        const bool selected = k == evolutionMenu_.slot();
        if (selected) K.glow(tab.x, tab.y, tab.w, tab.h, hud::withAlpha(hud::GOLD, 0.5f), 10 * u);
        K.b.draw(*icons_, double(tab.x + tab.w / 2), double(tab.y + tab.h / 2), tab.w - 6 * u, tab.h - 6 * u, iconAtlas_.uv(skillIconIndex(evolutionMenu_.cls(), k)), selected ? 0xffffffffu : packColor(150, 146, 140));
        K.b.shape(tab.x, tab.y, tab.w, tab.h, ShapeStyle{0, selected ? hud::GOLD : BRASS, 7 * u, 2.5f * u});
        K.keycap(std::to_string(k + 1), tab.x - 4 * u, tab.y - 5 * u, 16 * u);
        evolutionPips(K, composedAbility(classDef(evolutionMenu_.cls()).skills[size_t(k)].id, progress.of(evolutionMenu_.cls(), k)).def, tab.x + tab.w / 2, tab.y + tab.h + 7 * u);
    }

    drawPathTabs(K, L);
    drawAboutPath(K, L);
    K.b.clip(L.web.x, L.web.y, L.web.w, L.web.h);
    drawGear(K, L.centreX, L.coreY, L.coreSize * 1.8f, 30, -time * GEAR_SPEED * 0.5f, packColor(48, 38, 27));
    drawDisc(K, L.centreX, L.coreY, L.coreSize * 1.5f, WINDOW, BRASS_DARK, 2 * u);
    drawEvolutionPaths(K, L);
    drawEvolutionNodes(K, L);
    const EvolutionDefinition& direction = ability.directions[size_t(evolutionMenu_.path())];
    const HeroBox& last = L.nodes[size_t(webNode(rankSpoke(evolutionMenu_.path()), EVOLUTION_RINGS - 1))];
    if (direction.tiered) {
        const int first = evolutionMenu_.path() * SPOKES_PER_DIRECTION;
        for (int way = 0; way < SPOKES_PER_DIRECTION; ++way) {
            const HeroBox& top = L.nodes[size_t(webNode(first + way, EVOLUTION_RINGS - 1))];
            const std::string& name = direction.ways[size_t(way)].name;
            K.text(name, top.x + top.w / 2, top.y - 16 * u, K.font.fit(name, K.title(16, hud::mix(packed(direction.colour), hud::TEXT, 0.35f)), 134 * L.scale, 9 * u).at(Align::Center, VAlign::Middle));
        }
    } else if (direction.name != classThemeName(ability.classIndex, evolutionMenu_.path()))
        K.text(direction.name, last.x + last.w / 2, last.y - 16 * u, K.title(18, hud::mix(packed(direction.colour), hud::TEXT, 0.35f)).at(Align::Center, VAlign::Middle));
    drawGlow(K, L.centreX, L.coreY, L.coreSize * 1.2f, hud::withAlpha(hud::GOLD, 0.25f + 0.1f * std::sin(time * BREATH_SPEED)), 22 * u);
    drawGear(K, L.centreX, L.coreY, L.coreSize * 1.12f, 18, time * GEAR_SPEED, BRASS);
    const float icon = L.coreSize * 0.86f;
    K.b.shape(L.centreX - icon / 2 - 4 * u, L.coreY - icon / 2 - 4 * u, icon + 8 * u, icon + 8 * u, ShapeStyle{WELL, BRASS_LIGHT, 10 * u, 2 * u});
    K.b.draw(*icons_, double(L.centreX), double(L.coreY), icon, icon, iconAtlas_.uv(skillIconIndex(evolutionMenu_.cls(), evolutionMenu_.slot())));
    if (evolutionMenu_.view() == WebView{}) K.text("ZIEHEN VERSCHIEBT, MAUSRAD ZOOMT", L.web.x + 18 * u, L.web.y + L.web.h - 12 * u, K.label(10, hud::FAINT).at(Align::Left, VAlign::Middle));
    K.b.unclip();

    const bool planned = evolutionMenu_.hasPlan(progress);
    const bool offersPath = evolutionMenu_.offersPath(progress);
    for (EvolutionButton button : L.buttons) {
        const bool applies = button.action == EvolutionKey::Apply, resets = button.action == EvolutionKey::Reset;
        if (applies && offersPath) button.label = "Diesen Pfad gehen";
        const bool usable = planned || (applies && offersPath) || (resets && !evolutionMenu_.onlyLooks(progress) && evolutionMenu_.owned(progress).invested() > 0);
        const HeroBox& b = button.box;
        const bool hovered = b.contains(evolutionMouseX_, evolutionMouseY_);
        K.b.shape(b.x, b.y, b.w, b.h, ShapeStyle{usable ? hovered ? packColor(118, 84, 40, 245) : packColor(84, 60, 32, 240) : packColor(36, 33, 30, 220), usable ? BRASS_LIGHT : packColor(90, 80, 66), 6 * u, 1.5f * u, 1, 0.6f});
        const TextStyle label = K.label(12, usable ? hud::TEXT : hud::FAINT);
        const float cap = 18 * u, width = K.keycapWidth(button.key, cap) + 7 * u + K.measure(button.label, label), x = b.x + (b.w - width) / 2;
        const float after = K.keycap(button.key, x, b.y + (b.h - cap) / 2, cap, usable ? hud::TEXT : hud::FAINT);
        K.text(button.label, x + after + 7 * u, b.y + b.h / 2, TextStyle(label).at(Align::Left, VAlign::Middle));
    }
    const std::string invested = "In dieser Faehigkeit: " + buildText(evolutionMenu_.owned(progress), evolutionMenu_.tiered()) + (planned ? "   geplant: " + buildText(evolutionMenu_.planned(progress), evolutionMenu_.tiered()) : "");
    const std::string& notice = evolutionMenu_.notice();
    K.text(notice.empty() ? invested : notice, box.x + box.w / 2, L.buttons[0].box.y - 15 * u, K.body(14, notice.empty() ? hud::DIM : hud::GOLD).at(Align::Center, VAlign::Middle));
}

void Game::drawEvolutionPreview(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u;
    const HeroBox& box = L.preview;
    if (!arena_) {
        K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{WINDOW, 0, 8 * u, 0, 1, 0.7f});
        K.text("Die Vorschau gibt es nicht waehrend eines Einsatzes.", box.x + box.w / 2, box.y + box.h / 2, K.body(16, hud::DIM).at(Align::Center, VAlign::Middle));
        return drawEngravedFrame(K, box);
    }
    const float strip = 30 * u;
    K.b.shape(box.x, box.y, box.w, strip, ShapeStyle{packColor(10, 9, 9, 190), 0, 8 * u});
    K.b.shape(box.x, box.y + box.h - strip, box.w, strip, ShapeStyle{packColor(10, 9, 9, 190), 0, 8 * u});
    K.text("VORFUEHRRAUM", box.x + 24 * u, box.y + strip / 2 + 2 * u, K.label(12, hud::GOLD).at(Align::Left, VAlign::Middle));
    K.text("Vorschau  " + buildText(rehearsed_.second, evolutionMenu_.tiered()), box.x + box.w - 24 * u, box.y + strip / 2 + 2 * u, K.label(12, hud::TEXT).at(Align::Right, VAlign::Middle));
    const ArenaReport& report = arena_->report();
    const float uses = float(std::max(report.casts, 1));
    std::string measured = "Weg " + decimal(report.travelled) + " m";
    for (const auto& [name, value] : {std::pair{"Schaden", report.damage}, std::pair{"Heilung", report.healing}})
        if (value > 0) measured += "    " + std::string(name) + " " + decimal(std::round(value / uses));
    if (report.shield > 0) measured += "    Schild " + decimal(std::round(report.shield));
    K.text(measured, box.x + 24 * u, box.y + box.h - strip / 2 - 2 * u, K.body(14, hud::TEXT).at(Align::Left, VAlign::Middle));
    K.text("je Einsatz, eine Uebungspuppe", box.x + box.w - 24 * u, box.y + box.h - strip / 2 - 2 * u, K.body(13, hud::DIM).at(Align::Right, VAlign::Middle));
    drawEngravedFrame(K, box);
}

void Game::drawEvolutionDetails(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u;
    const EvolutionProgress& progress = sim_->progress().evolution;
    const int level = sim_->progress().level;
    const AbilityDefinition& ability = evolutionMenu_.ability();
    const EvolutionNode node = evolutionMenu_.focus();
    const EvolutionRank& rank = ability.node(node.index);
    const NodeState state = evolutionMenu_.state(node, progress, level);
    const AbilityBuild now = evolutionMenu_.owned(progress), then = evolutionMenu_.previewed(progress);
    const ComposedAbility& current = composedAbility(ability.base.id, now);
    const ComposedAbility& next = composedAbility(ability.base.id, then);
    const ComposedAbility& withRank = then.has(node.index) ? next : composedAbility(ability.base.id, ability.choose(then, node.index));
    const HeroBox& box = L.details;
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{WINDOW, 0, 8 * u, 0, 1, 0.7f});
    drawEngravedFrame(K, box);

    const float pad = 26 * u, gap = 24 * u, column = (box.w - 2 * pad - gap) / 2;
    const float top = box.y + 24 * u, bottom = box.y + box.h - 22 * u;
    TextColumn tip{K, box.x + pad, top, column * 0.92f, bottom};
    tip.heading(titleOfNode(ability, node.index), hud::mix(packed(ability.nodeColour(node.index)), hud::TEXT, 0.35f));
    K.text(rank.name, tip.x, tip.y, K.font.fit(rank.name, K.title(23, hud::TEXT), tip.w, 12 * u));
    tip.gap(32);
    tip.line(rankTooltip(withRank, rank), hud::TEXT);
    tip.gap(4);
    tip.heading("DAUERHAFT FUER DEN HELDEN");
    StatBoosts lasting;
    for (const StatBoost& boost : rank.boosts) lasting.add(boost);
    tip.line(boostSummary(lasting), hud::GOOD);
    tip.gap(6);
    const int cost = state == NodeState::Swap ? 0 : skillPoints().nodeCost(ability, node.index);
    tip.heading(std::string(stateText(state)) + (state == NodeState::Owned ? "" : "  \xC2\xB7  " + std::to_string(cost) + (cost == 1 ? " PUNKT" : " PUNKTE")), stateColour(state));
    const AbilityBuild route = evolutionMenu_.routeTo(node, progress);
    const int price = state == NodeState::Locked ? evolutionMenu_.routeCost(node, progress) : cost;
    tip.line(requirementText(ability, node, state, price, evolutionMenu_.pointsLeft(progress, level), route.invested() - evolutionMenu_.planned(progress).invested()), hud::DIM, 14);
    tip.gap(8);
    tip.heading(evolutionMenu_.tiered() ? "RICHTUNG" : isRankNode(node.index) ? "PFAD" : "WEGE");
    tip.line(aboutNode(ability, node.index), hud::DIM, 14);

    EvolutionProgress wished = progress;
    wished.builds[ability.id] = then;
    wished.paths[size_t(evolutionMenu_.cls())] = evolutionMenu_.path();
    const StatBoosts owned = progress.boosts(evolutionMenu_.cls()), planned = wished.boosts(evolutionMenu_.cls());
    const std::string gains = boostSummary(planned);
    if (!gains.empty()) {
        tip.gap(8);
        tip.heading("HELDENWERTE DIESES PFADS");
        tip.line(gains, owned == planned ? hud::TEXT : hud::GOOD, 14);
    }

    const float dividerX = box.x + pad + column * 0.92f + gap / 2;
    K.b.shape(dividerX, top, std::max(1.0f, u), bottom - top, ShapeStyle{hud::withAlpha(BRASS, 0.5f)});
    TextColumn sum{K, dividerX + gap / 2, top, box.x + box.w - pad - dividerX - gap / 2, bottom};
    const bool changes = !(now == then);
    const std::string themeNow = themeSummary(current.def), themeNext = themeSummary(next.def);
    sum.heading(changes ? "VORSCHAU: THEMA" : "THEMA");
    sum.line(themeNext, themeNext == themeNow ? hud::TEXT : hud::GOOD);
    sum.gap(4);
    sum.heading(changes ? "VORSCHAU: BEWEGUNG" : "BEWEGUNG");
    const std::string way = movementSummary(next.def);
    sum.line(way, way == movementSummary(current.def) ? hud::TEXT : hud::GOOD);
    sum.gap(5);
    sum.heading(changes ? "VORSCHAU: WIRKUNG" : "WIRKUNG");
    const std::vector<std::string> before = effectSummary(current.def);
    for (const std::string& line : effectSummary(next.def)) sum.bullet(line, holds(before, line) ? hud::TEXT : hud::GOOD, holds(before, line) ? BRASS_LIGHT : hud::GOOD);
    sum.gap(4);
    sum.line(changeText("Abklingzeit", current.def.cooldown, next.def.cooldown, " s"), hud::DIM, 14);
}

void Game::drawPointedNode(const hud::Kit& K, const EvolutionLayout& L) {
    const auto node = evolutionMenu_.dragsWeb() ? std::nullopt : L.nodeAt(evolutionMouseX_, evolutionMouseY_);
    if (!node) return;
    constexpr float WIDTH = 330, INSIDE = 18, BESIDE = 14;
    const float u = K.u, inside = INSIDE * u, width = WIDTH * u;
    const EvolutionProgress& progress = sim_->progress().evolution;
    const int level = sim_->progress().level;
    const AbilityDefinition& ability = evolutionMenu_.ability();
    const EvolutionRank& rank = ability.node(node->index);
    const NodeState state = evolutionMenu_.state(*node, progress, level);
    const AbilityBuild plan = evolutionMenu_.planned(progress), with = evolutionMenu_.routeTo(*node, progress);
    const uint32_t tint = hud::mix(packed(ability.nodeColour(node->index)), hud::TEXT, 0.35f);
    StatBoosts lasting;
    for (const StatBoost& boost : rank.boosts) lasting.add(boost);
    const int cost = state == NodeState::Swap ? 0 : skillPoints().nodeCost(ability, node->index), price = state == NodeState::Locked ? evolutionMenu_.routeCost(*node, progress) : cost;
    const auto tell = [&](TextColumn column) {
        column.heading(titleOfNode(ability, node->index), tint);
        column.line(rank.name, hud::TEXT, 21);
        column.line(rankTooltip(composedAbility(ability.base.id, ability.choose(with, node->index)), rank), hud::TEXT);
        column.line("Dauerhaft: " + boostSummary(lasting), hud::GOOD, 14);
        column.heading(std::string(stateText(state)) + (state == NodeState::Owned ? "" : "  \xC2\xB7  " + std::to_string(cost) + (cost == 1 ? " PUNKT" : " PUNKTE")), stateColour(state));
        if (state != NodeState::Owned) column.line(requirementText(ability, *node, state, price, evolutionMenu_.pointsLeft(progress, level), with.invested() - plan.invested()), hud::DIM, 14);
        return column.y;
    };
    const float unlimited = std::numeric_limits<float>::max(), height = tell({K, 0, 0, width - 2 * inside, unlimited, true}) + 2 * inside - 8 * u;
    const HeroBox& at = L.nodes[size_t(node->index)];
    const bool fitsRight = at.x + at.w + BESIDE * u + width < L.tree.x + L.tree.w;
    const float x = fitsRight ? at.x + at.w + BESIDE * u : std::max(L.tree.x, at.x - BESIDE * u - width);
    const float y = std::clamp(at.y + at.h / 2 - height / 2, L.tree.y, std::max(L.tree.y, L.tree.y + L.tree.h - height));
    K.b.shape(x, y, width, height, ShapeStyle{packColor(14, 12, 12, 252), BRASS_LIGHT, 8 * u, 1.5f * u, 1, 0.8f});
    tell({K, x + inside, y + inside, width - 2 * inside, unlimited});
}

void Game::drawEvolution(int w, int h) {
    const hud::Kit K = hudKit();
    const EvolutionLayout L = evolutionLayout(w, h, K.u, evolutionMenu_.view(), evolutionMenu_.ability().paths, evolutionMenu_.path(), evolutionMenu_.tiered());
    evolutionTime_ += hudDt_;
    const HeroBox& hole = L.preview;
    const uint32_t shade = packColor(6, 6, 8, 215);
    K.b.rect(0, 0, float(w), hole.y, shade);
    K.b.rect(0, hole.y, hole.x, hole.h, shade);
    K.b.rect(hole.x + hole.w, hole.y, float(w) - hole.x - hole.w, hole.h, shade);
    K.b.rect(0, hole.y + hole.h, float(w), float(h) - hole.y - hole.h, shade);
    drawEvolutionTree(K, L);
    drawEvolutionPreview(K, L);
    drawEvolutionDetails(K, L);
    drawPointedNode(K, L);
}

void Game::evolutionPips(const hud::Kit& K, const SkillDef& ability, float centreX, float y) const {
    if (ability.build.invested() == 0) return;
    const float u = K.u, pip = 5 * u, step = 5 * u;
    const AbilityDefinition& definition = *abilityLibrary().find(ability.id);
    int majors = 0;
    for (int n = 0; n < EVOLUTION_NODES; ++n) majors += definition.isKey(n) && ability.build.has(n);
    float x = centreX - (float(majors - 1) * step + pip) / 2;
    for (int n = 0; n < EVOLUTION_NODES; ++n) {
        if (!definition.isKey(n) || !ability.build.has(n)) continue;
        K.b.shape(x, y - pip / 2, pip, pip, ShapeStyle{packed(definition.nodeColour(n)), hud::INK, pip / 2, std::max(1.0f, u * 0.7f)});
        x += step;
    }
    K.text(std::to_string(ability.build.invested()), centreX, y + 9 * u, K.label(9, hud::DIM).at(Align::Center, VAlign::Middle));
}

}  // namespace game
