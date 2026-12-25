#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

#include "game/content/skill_icons.hpp"
#include "game/game.hpp"
#include "game/sim/ability_composer.hpp"
#include "game/ui/control_input.hpp"

namespace game {
using namespace mm;

namespace {
constexpr std::array<const char*, EVOLUTION_RANKS> NUMERALS{"I", "II", "III"};
constexpr uint32_t BRASS = packColor(150, 112, 58), BRASS_LIGHT = packColor(222, 184, 112), BRASS_DARK = packColor(62, 44, 24);
constexpr uint32_t WINDOW = packColor(17, 15, 15, 244), WELL = packColor(8, 8, 10, 235);
constexpr float GEAR_SPEED = 0.18f, BREATH_SPEED = 3.0f;

constexpr float PREVIEW_CLEARANCE = 13.0f, EYE_HEIGHT = 1.0f;
constexpr float PREVIEW_AHEAD = 3.0f, PREVIEW_FOCUS_HEIGHT = 0.9f, PREVIEW_PITCH = 0.42f, PREVIEW_FOV = 0.8f;
constexpr float PREVIEW_NEAREST = 7.0f, PREVIEW_FARTHEST = 18.0f, PREVIEW_ZOOM_STEP = 0.7f, PREVIEW_WALL_GAP = 0.4f;
constexpr float PREVIEW_FOLLOW = 4.0f;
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

uint32_t packed(const Vec3& colour, float level = 1) {
    const auto channel = [&](float c) { return uint8_t(std::clamp(c * level, 0.0f, 1.0f) * 255); };
    return packColor(channel(colour.x), channel(colour.y), channel(colour.z));
}

std::string buildText(AbilityBuild build) {
    std::string text = std::to_string(build.rank(0)) + " / " + std::to_string(build.rank(1)) + " / " + std::to_string(build.rank(2));
    if (build.bridges() > 0) text += "  +" + std::to_string(build.bridges()) + (build.bridges() == 1 ? " Bruecke" : " Bruecken");
    if (build.crowned()) text += "  +Krone";
    return text + "  (" + std::to_string(build.invested()) + " Knoten)";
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
        case NodeState::Locked: return "ENTFERNT";
    }
    return "";
}

uint32_t stateColour(NodeState state) {
    switch (state) {
        case NodeState::Owned: return hud::GOLD;
        case NodeState::Planned: return hud::GOOD;
        case NodeState::Open: return hud::TEXT;
        case NodeState::Unaffordable: return hud::HOSTILE;
        case NodeState::Locked: return hud::FAINT;
    }
    return hud::TEXT;
}

void drawDisc(const hud::Kit& K, float x, float y, float size, uint32_t fill, uint32_t border = 0, float width = 0, float gradient = 1) {
    K.b.shape(x - size / 2, y - size / 2, size, size, ShapeStyle{fill, border, size / 2, width, 1, gradient});
}

void drawGlow(const hud::Kit& K, float x, float y, float size, uint32_t colour, float softness) {
    K.b.shape(x - size / 2, y - size / 2, size, size, ShapeStyle{colour, 0, size / 2, 0, softness});
}

void drawGear(const hud::Kit& K, float x, float y, float size, int teeth, float turn, uint32_t colour) {
    const float tooth = size * PI / float(teeth) * 0.5f, height = size * 0.09f;
    for (int k = 0; k < teeth; ++k) {
        const float angle = turn + float(k) * 2 * PI / float(teeth), reach = size / 2 + height * 0.3f;
        const float cx = x + std::sin(angle) * reach, cy = y - std::cos(angle) * reach;
        K.b.shape(cx - tooth / 2, cy - height / 2, tooth, height, ShapeStyle{colour, BRASS_DARK, height * 0.2f, std::max(1.0f, K.u * 0.7f), 1, 0.75f}, angle);
    }
    drawDisc(K, x, y, size, colour, BRASS_DARK, std::max(1.0f, K.u), 0.6f);
}

void drawRivet(const hud::Kit& K, float x, float y) {
    drawDisc(K, x, y + K.u, 9 * K.u, packColor(0, 0, 0, 140));
    drawDisc(K, x, y, 8 * K.u, BRASS_LIGHT, BRASS_DARK, std::max(1.0f, K.u), 0.5f);
}

void drawEngravedFrame(const hud::Kit& K, const HeroBox& box) {
    const float u = K.u, line = std::max(1.0f, u);
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{0, BRASS, 8 * u, 4 * u, 1, 0.7f});
    K.b.shape(box.x + 1.2f * u, box.y + 1.2f * u, box.w - 2.4f * u, box.h - 2.4f * u, ShapeStyle{0, hud::withAlpha(BRASS_LIGHT, 0.75f), 7 * u, line});
    K.b.shape(box.x + 8 * u, box.y + 8 * u, box.w - 16 * u, box.h - 16 * u, ShapeStyle{0, hud::withAlpha(BRASS, 0.45f), 5 * u, line});
    constexpr float NOTCH_STEP = 14, NOTCH = 4;
    const int notches = int((box.w - 80 * u) / (NOTCH_STEP * u));
    const float start = box.x + (box.w - float(notches - 1) * NOTCH_STEP * u) / 2;
    for (int k = 0; k < notches; ++k)
        for (const float y : {box.y + 5 * u, box.y + box.h - 5 * u})
            K.b.shape(start + float(k) * NOTCH_STEP * u - NOTCH * u / 2, y - line / 2, NOTCH * u, line, ShapeStyle{hud::withAlpha(BRASS_LIGHT, 0.5f)});
    for (const float x : {box.x + 9 * u, box.x + box.w - 9 * u})
        for (const float y : {box.y + 9 * u, box.y + box.h - 9 * u}) {
            K.diamond(x, y, 17 * u, BRASS_DARK, BRASS_LIGHT);
            drawRivet(K, x, y);
        }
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

struct TextColumn {
    const hud::Kit& K;
    float x, y, w, bottom;

    void heading(const std::string& text, uint32_t colour = hud::GOLD_DEEP) {
        if (y > bottom) return;
        K.text(text, x, y, K.label(12, colour));
        y += 21 * K.u;
    }
    void line(const std::string& text, uint32_t colour, float size = 15) {
        if (y + size * K.u > bottom) return;
        y += K.font.drawWrapped(K.b, text, x, y, w, K.body(size, colour)) + 10 * K.u;
    }
    void bullet(const std::string& text, uint32_t colour, uint32_t mark) {
        if (y + 15 * K.u > bottom) return;
        K.diamond(x + 5 * K.u, y + 7 * K.u, 8 * K.u, mark);
        y += K.font.drawWrapped(K.b, text, x + 17 * K.u, y, w - 17 * K.u, K.body(14, colour)) + 10 * K.u;
    }
    void gap(float px) { y += px * K.u; }
};

std::string titleOfNode(const AbilityDefinition& ability, int node) {
    if (node == CROWN_NODE) return "KRONE";
    if (!isMajorNode(node)) {
        const int spoke = spokeOfNode(node);
        const std::string where = spoke % SPOKES_PER_DIRECTION == BRIDGE_SPOKE ? "GRENZLAND" : ability.directions[size_t(((spoke + 1) / SPOKES_PER_DIRECTION) % EVOLUTION_DIRECTIONS)].name;
        return where + "  \xC2\xB7  RING " + std::to_string(ringOfNode(node) + 1);
    }
    if (isBridgeNode(node)) {
        const int k = bridgeOfNode(node);
        return "BRUECKE  \xC2\xB7  " + ability.directions[size_t(k)].name + " + " + ability.directions[size_t(secondDirectionOfBridge(k))].name;
    }
    return ability.directions[size_t(directionOfNode(node))].name + "  \xC2\xB7  RANG " + NUMERALS[size_t(rankOfNode(node) - 1)];
}

std::string aboutNode(const AbilityDefinition& ability, int node) {
    if (node == CROWN_NODE) return "Das Meisterstueck der Faehigkeit. Jedes Paar von Bruecken fuehrt hierher.";
    if (isBridgeNode(node)) return "Verbindet zwei Richtungen und oeffnet die Krone.";
    if (isRankNode(node)) return ability.directions[size_t(directionOfNode(node))].text;
    return "Jeder Nachbarknoten fuehrt hierher.";
}

std::string requirementText(const AbilityDefinition& ability, EvolutionNode node, NodeState state, int price, int pointsLeft, int routeNodes) {
    if (state == NodeState::Locked) {
        std::string text = "Noch nicht angeschlossen. Klick plant den guenstigsten Weg: " + std::to_string(routeNodes) + " Knoten, " + std::to_string(price) + " Punkte.";
        if (const int needed = ability.requiredRank(node.index); needed >= 0) text += " Fuehrt ueber " + ability.node(needed).name + ".";
        return text;
    }
    const int missing = price - pointsLeft;
    if (state == NodeState::Unaffordable) return missing == 1 ? "Es fehlt 1 Punkt. Stufenaufstiege bringen neue." : "Es fehlen " + std::to_string(missing) + " Punkte. Stufenaufstiege bringen neue.";
    if (state == NodeState::Planned) return "Wird mit R eingebaut, Klick nimmt es zurueck.";
    if (state == NodeState::Open) return "Klick oder Enter plant diesen Knoten ein.";
    return "Wirkt in jedem Einsatz dieser Faehigkeit.";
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
    actorFx_.clear();
    liveEffects_.clear();
    sparks_.clear();
    texts_.clear();
    trails_.clear();
}

float Game::freeWay(const Vec3& from, const Vec3& direction, float distance) const {
    float reached = distance;
    if (authoredMap_.loaded && !authoredMap_.collision.empty()) authoredMap_.collision.raycast(from, direction, distance, reached);
    return std::min(reached, distance);
}

float Game::roomiestYaw(const Vec3& at) const {
    constexpr int CHOICES = 16;
    const float facing = sim_->player().anim.yaw;
    float best = facing, widest = -1;
    for (int k = 0; k < CHOICES; ++k) {
        const float yaw = facing + float(k) * 2 * PI / CHOICES;
        float way = PREVIEW_CLEARANCE;
        for (const float aside : {-0.25f, 0.0f, 0.25f}) way = std::min(way, freeWay(at + Vec3{0, EYE_HEIGHT, 0}, {std::sin(yaw + aside), 0, std::cos(yaw + aside)}, PREVIEW_CLEARANCE));
        if (way > widest + 0.5f) best = yaw, widest = way;
    }
    return best;
}

void Game::openEvolution() {
    const Actor& p = sim_->player();
    partyPanel_ = false;
    evolutionMenu_.open(p.cls);
    evolutionHp_ = p.hp;
    if (sim_->run().active) return;
    TrainingPlace place;
    place.at = {p.anim.pos.x, p.anim.pos.z};
    place.yaw = roomiestYaw(p.anim.pos);
    place.floor = p.anim.pos.y;
    place.prepare = [this](WorldSim& sim) {
        sim.setMap(&map_);
        sim.setAuthoredCollision(&authoredMap_.collision);
    };
    changeStage(std::make_unique<TrainingArena>(hf_, [](float, float, float, std::vector<Collider>&) {}, p.cls, lookSex(p.look), place));
    arenaPlace_ = std::move(place);
    previewFocus_ = p.anim.pos;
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
    for (const EvolutionRequest& request : requests) {
        const EvolutionAnswer answer = sim_->requestEvolution(request);
        evolutionMenu_.say(evolutionAnswerText(answer));
        if (answer != EvolutionAnswer::Granted) break;
    }
    if (!requests.empty()) storeSave();
}

bool Game::updateEvolution(Input& in) {
    if (menu_.open() || heroMenu_.isOpen()) return false;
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
        if (pressed(in, control)) askForEvolution(evolutionMenu_.press(key, progress, level));
    for (int k = 0; k < SKILL_SLOTS; ++k)
        if (in.wasPressed(controlBinding(Control::Skills).keys[size_t(k)])) evolutionMenu_.selectSlot(k);
    readEvolutionMouse(in);
    showPlannedAbility();
    return true;
}

void Game::readEvolutionMouse(Input& in) {
    previewDistance_ = std::clamp(previewDistance_ - float(in.consumeWheel()) * PREVIEW_ZOOM_STEP, PREVIEW_NEAREST, PREVIEW_FARTHEST);
    if (window_.mouseCaptured()) return;
    const float ratio = float(window_.pixelRatio()), x = float(in.mouseX) * ratio, y = float(in.mouseY) * ratio;
    const bool moved = std::abs(x - evolutionMouseX_) + std::abs(y - evolutionMouseY_) > 0.5f, clicked = in.mousePressed(key::MOUSE_LEFT);
    evolutionMouseX_ = x, evolutionMouseY_ = y;
    const EvolutionLayout L = evolutionLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2);
    const EvolutionProgress& progress = sim_->progress().evolution;
    if (const auto node = L.nodeAt(x, y)) {
        if (moved) evolutionMenu_.focusOn(*node);
        if (clicked) evolutionMenu_.toggle(*node, progress, sim_->progress().level);
    }
    if (!clicked) return;
    if (const int tab = L.tabAt(x, y); tab >= 0) evolutionMenu_.selectSlot(tab);
    if (const EvolutionButton* button = L.buttonAt(x, y)) askForEvolution(evolutionMenu_.press(button->action, progress, sim_->progress().level));
}

void Game::updateArena(float dt) {
    if (arena_) arena_->update(std::min(dt, LONGEST_ARENA_STEP));
}

void Game::aimPreviewCamera(float dt) {
    const Vec2 facing{std::sin(arenaPlace_.yaw), std::cos(arenaPlace_.yaw)};
    const Vec3 middle = Vec3{arenaPlace_.at.x + facing.x * PREVIEW_AHEAD, arenaPlace_.floor.value_or(0), arenaPlace_.at.y + facing.y * PREVIEW_AHEAD};
    const Vec3 wanted = (middle + arena_->performer().anim.pos) * 0.5f + Vec3{0, PREVIEW_FOCUS_HEIGHT, 0};
    previewFocus_ = previewFocus_ + (wanted - previewFocus_) * (1.0f - std::exp(-dt * PREVIEW_FOLLOW));

    Vec3 back{0, 1, 0};
    float distance = -1;
    for (const float aside : {-1.8f, 1.8f, -1.4f, 1.4f, -2.3f, 2.3f, -1.0f, 1.0f}) {
        const float yaw = arenaPlace_.yaw + aside;
        const Vec3 direction{std::sin(yaw) * std::cos(PREVIEW_PITCH), std::sin(PREVIEW_PITCH), std::cos(yaw) * std::cos(PREVIEW_PITCH)};
        const float free = freeWay(previewFocus_, direction, previewDistance_ + PREVIEW_WALL_GAP) - PREVIEW_WALL_GAP;
        if (free > distance + 0.5f) back = direction, distance = free;
    }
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
    for (int node = 0; node < CROWN_NODE; ++node) {
        join(node, webNode((spokeOfNode(node) + 1) % EVOLUTION_SPOKES, ringOfNode(node)));
        if (ringOfNode(node) + 1 < EVOLUTION_RINGS) join(node, node + 1);
    }
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) {
        const int entry = webNode(d * SPOKES_PER_DIRECTION, 0);
        const float angle = evolutionBranchAngle(d);
        const PipeEnd core{L.centreX + std::sin(angle) * L.coreSize * 0.5f, L.centreY - std::cos(angle) * L.coreSize * 0.5f};
        drawLink(K, core, middle(entry), build.has(entry) ? packed(ability.directions[size_t(d)].colour) : hud::withAlpha(BRASS, 0.6f), 4 * u);
    }
}

void Game::drawEvolutionNodes(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u, time = evolutionTime_;
    const EvolutionProgress& progress = sim_->progress().evolution;
    const int level = sim_->progress().level;
    const AbilityDefinition& ability = evolutionMenu_.ability();
    const AbilityBuild build = evolutionMenu_.planned(progress);
    for (int n = 0; n < EVOLUTION_NODES; ++n) {
        const HeroBox& box = L.nodes[size_t(n)];
        const float x = box.x + box.w / 2, y = box.y + box.h / 2;
        const uint32_t energy = packed(ability.nodeColour(n));
        const bool focused = n == evolutionMenu_.focus().index;
        const bool owned = evolutionMenu_.owned(progress).has(n), planned = !owned && build.has(n);
        if (isMajorNode(n)) {
            const char* label = isRankNode(n) ? NUMERALS[size_t(rankOfNode(n) - 1)] : n == CROWN_NODE ? "K" : "+";
            drawNode(K, box, label, skillPoints().nodeCost(n), energy, evolutionMenu_.state({n}, progress, level), focused, time);
            continue;
        }
        if (focused) drawGlow(K, x, y, box.w * 2.0f, hud::withAlpha(hud::GOLD, 0.8f), 8 * u);
        const bool open = !owned && !planned && ability.opens(build, n);
        const float breath = planned ? 0.65f + 0.3f * std::sin(time * BREATH_SPEED) : 1.0f;
        if (owned || planned) drawGlow(K, x, y, box.w * 1.5f, hud::withAlpha(energy, 0.45f * breath), 7 * u);
        const uint32_t fill = owned || planned ? hud::withAlpha(energy, breath) : hud::mix(WELL, energy, open ? 0.3f : 0.1f);
        const uint32_t rim = focused ? hud::GOLD : open ? BRASS_LIGHT : BRASS_DARK;
        if (ringOfNode(n) == EVOLUTION_RINGS - 1) K.diamond(x, y, box.w * 1.1f, fill, rim);
        else drawDisc(K, x, y, box.w * 0.82f, fill, rim, std::max(1.0f, 1.3f * u));
    }
}

void Game::drawCrownSockets(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u;
    const AbilityDefinition& ability = evolutionMenu_.ability();
    const AbilityBuild build = evolutionMenu_.planned(sim_->progress().evolution);
    const HeroBox& crown = L.nodes[CROWN_NODE];
    const float socket = 13 * u, spacing = 19 * u, x = crown.x + crown.w / 2, y = crown.y + crown.h + 14 * u;
    for (int k = 0; k < EVOLUTION_BRIDGES; ++k) {
        const bool lit = build.has(bridgeNode(k));
        drawDisc(K, x + float(k - 1) * spacing, y, socket, lit ? packed(ability.nodeColour(bridgeNode(k))) : WELL, lit ? BRASS_LIGHT : BRASS_DARK, std::max(1.0f, u));
    }
    K.text(std::to_string(std::min(build.bridges(), BRIDGES_FOR_CROWN)) + " VON " + std::to_string(BRIDGES_FOR_CROWN) + " BRUECKEN", x, y + 17 * u, K.label(10, hud::DIM).at(Align::Center, VAlign::Middle));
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
    K.text("WERKSTATT DER FAEHIGKEITEN", left, box.y + 24 * u, K.label(12, hud::GOLD_DEEP));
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

    drawGear(K, L.centreX, L.centreY, L.coreSize * 1.8f, 30, -time * GEAR_SPEED * 0.5f, packColor(48, 38, 27));
    drawDisc(K, L.centreX, L.centreY, L.coreSize * 1.5f, WINDOW, BRASS_DARK, 2 * u);
    drawEvolutionPaths(K, L);
    drawEvolutionNodes(K, L);
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) {
        const EvolutionDefinition& direction = ability.directions[size_t(d)];
        const HeroBox& last = L.nodes[size_t(webNode(d * SPOKES_PER_DIRECTION, EVOLUTION_RINGS - 1))];
        const float labelY = d == 0 ? last.y - 17 * u : last.y + last.h + 17 * u;
        K.text(direction.name, last.x + last.w / 2, labelY, K.title(19, hud::mix(packed(direction.colour), hud::TEXT, 0.35f)).at(Align::Center, VAlign::Middle));
    }
    drawCrownSockets(K, L);
    drawGlow(K, L.centreX, L.centreY, L.coreSize * 1.2f, hud::withAlpha(hud::GOLD, 0.25f + 0.1f * std::sin(time * BREATH_SPEED)), 22 * u);
    drawGear(K, L.centreX, L.centreY, L.coreSize * 1.12f, 18, time * GEAR_SPEED, BRASS);
    const float icon = L.coreSize * 0.86f;
    K.b.shape(L.centreX - icon / 2 - 4 * u, L.centreY - icon / 2 - 4 * u, icon + 8 * u, icon + 8 * u, ShapeStyle{WELL, BRASS_LIGHT, 10 * u, 2 * u});
    K.b.draw(*icons_, double(L.centreX), double(L.centreY), icon, icon, iconAtlas_.uv(skillIconIndex(evolutionMenu_.cls(), evolutionMenu_.slot())));

    const bool planned = evolutionMenu_.hasPlan(progress);
    for (const EvolutionButton& button : L.buttons) {
        const bool usable = button.action == EvolutionKey::Reset ? evolutionMenu_.owned(progress).invested() > 0 || planned : planned;
        const HeroBox& b = button.box;
        const bool hovered = b.contains(evolutionMouseX_, evolutionMouseY_);
        K.b.shape(b.x, b.y, b.w, b.h, ShapeStyle{usable ? hovered ? packColor(118, 84, 40, 245) : packColor(84, 60, 32, 240) : packColor(36, 33, 30, 220), usable ? BRASS_LIGHT : packColor(90, 80, 66), 6 * u, 1.5f * u, 1, 0.6f});
        const TextStyle label = K.label(12, usable ? hud::TEXT : hud::FAINT);
        const float cap = 18 * u, width = K.keycapWidth(button.key, cap) + 7 * u + K.measure(button.label, label), x = b.x + (b.w - width) / 2;
        const float after = K.keycap(button.key, x, b.y + (b.h - cap) / 2, cap, usable ? hud::TEXT : hud::FAINT);
        K.text(button.label, x + after + 7 * u, b.y + b.h / 2, TextStyle(label).at(Align::Left, VAlign::Middle));
    }
    const std::string invested = "In dieser Faehigkeit: " + buildText(evolutionMenu_.owned(progress)) + (planned ? "   geplant: " + buildText(evolutionMenu_.planned(progress)) : "");
    const std::string& notice = evolutionMenu_.notice();
    K.text(notice.empty() ? invested : notice, L.centreX, L.buttons[0].box.y - 15 * u, K.body(14, notice.empty() ? hud::DIM : hud::GOLD).at(Align::Center, VAlign::Middle));
}

void Game::drawEvolutionPreview(const hud::Kit& K, const EvolutionLayout& L) {
    const float u = K.u;
    const HeroBox& box = L.preview;
    if (!arena_) {
        K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{WINDOW, 0, 8 * u, 0, 1, 0.7f});
        K.text("Der Uebungsplatz ist im Einsatz nicht erreichbar.", box.x + box.w / 2, box.y + box.h / 2, K.body(16, hud::DIM).at(Align::Center, VAlign::Middle));
        return drawEngravedFrame(K, box);
    }
    const float strip = 30 * u;
    K.b.shape(box.x, box.y, box.w, strip, ShapeStyle{packColor(10, 9, 9, 190), 0, 8 * u});
    K.b.shape(box.x, box.y + box.h - strip, box.w, strip, ShapeStyle{packColor(10, 9, 9, 190), 0, 8 * u});
    K.text("UEBUNGSPLATZ", box.x + 24 * u, box.y + strip / 2 + 2 * u, K.label(12, hud::GOLD).at(Align::Left, VAlign::Middle));
    K.text("Vorschau  " + buildText(rehearsed_.second), box.x + box.w - 24 * u, box.y + strip / 2 + 2 * u, K.label(12, hud::TEXT).at(Align::Right, VAlign::Middle));
    const ArenaReport& report = arena_->report();
    const float uses = float(std::max(report.casts, 1));
    std::string measured = "Weg " + decimal(report.travelled) + " m";
    for (const auto& [name, value] : {std::pair{"Schaden", report.damage}, std::pair{"Heilung", report.healing}})
        if (value > 0) measured += "    " + std::string(name) + " " + decimal(std::round(value / uses));
    if (report.shield > 0) measured += "    Schild " + decimal(std::round(report.shield));
    K.text(measured, box.x + 24 * u, box.y + box.h - strip / 2 - 2 * u, K.body(14, hud::TEXT).at(Align::Left, VAlign::Middle));
    K.text("je Einsatz, 9 Ziele", box.x + box.w - 24 * u, box.y + box.h - strip / 2 - 2 * u, K.body(13, hud::DIM).at(Align::Right, VAlign::Middle));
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
    const ComposedAbility& withRank = then.has(node.index) ? next : composedAbility(ability.base.id, then.withNode(node.index));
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
    tip.gap(6);
    const int cost = skillPoints().nodeCost(node.index);
    tip.heading(std::string(stateText(state)) + (state == NodeState::Owned ? "" : "  \xC2\xB7  " + std::to_string(cost) + (cost == 1 ? " PUNKT" : " PUNKTE")), stateColour(state));
    const AbilityBuild route = evolutionMenu_.routeTo(node, progress);
    const int price = state == NodeState::Locked ? evolutionMenu_.routeCost(node, progress) : cost;
    tip.line(requirementText(ability, node, state, price, evolutionMenu_.pointsLeft(progress, level), route.invested() - evolutionMenu_.planned(progress).invested()), hud::DIM, 14);
    tip.gap(8);
    tip.heading(isRankNode(node.index) ? "RICHTUNG" : "WEGE");
    tip.line(aboutNode(ability, node.index), hud::DIM, 14);

    const float dividerX = box.x + pad + column * 0.92f + gap / 2;
    K.b.shape(dividerX, top, std::max(1.0f, u), bottom - top, ShapeStyle{hud::withAlpha(BRASS, 0.5f)});
    TextColumn sum{K, dividerX + gap / 2, top, box.x + box.w - pad - dividerX - gap / 2, bottom};
    const bool changes = !(now == then);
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

void Game::drawEvolution(int w, int h) {
    const hud::Kit K = hudKit();
    const EvolutionLayout L = evolutionLayout(w, h, K.u);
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
}

void Game::evolutionPips(const hud::Kit& K, const SkillDef& ability, float centreX, float y) const {
    if (ability.build.invested() == 0) return;
    const float u = K.u, pip = 5 * u, step = 5 * u;
    const AbilityDefinition& definition = *abilityLibrary().find(ability.id);
    int majors = 0;
    for (int n = 0; n < EVOLUTION_NODES; ++n) majors += isMajorNode(n) && ability.build.has(n);
    float x = centreX - (float(majors - 1) * step + pip) / 2;
    for (int n = 0; n < EVOLUTION_NODES; ++n) {
        if (!isMajorNode(n) || !ability.build.has(n)) continue;
        K.b.shape(x, y - pip / 2, pip, pip, ShapeStyle{packed(definition.nodeColour(n)), hud::INK, pip / 2, std::max(1.0f, u * 0.7f)});
        x += step;
    }
    K.text(std::to_string(ability.build.invested()), centreX, y + 9 * u, K.label(9, hud::DIM).at(Align::Center, VAlign::Middle));
}

}  // namespace game
