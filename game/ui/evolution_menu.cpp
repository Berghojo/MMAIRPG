#include "game/ui/evolution_menu.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace game {

namespace {
constexpr float MARGIN = 28, COLUMN_GAP = 18, PADDING = 22;
constexpr float TREE_SHARE = 0.47f, PREVIEW_SHARE = 0.46f;
constexpr float HEADER_HEIGHT = 66, TAB_SIZE = 62, TAB_GAP = 14, FOOTER_HEIGHT = 56;
constexpr float CORE_SIZE = 76, MINOR_SIZE = 36, NOTABLE_SIZE = 40, RANK_SIZE = 50;
constexpr float FIRST_RING_BELOW = 156, RING_STEP = 62, LANE_WIDTH = 140, CORE_BELOW = 290;
constexpr float NEEDED_ABOVE = 402, NEEDED_BELOW = 376, NEEDED_BESIDE = 190;
constexpr float PATH_TAB_HEIGHT = 28, PATH_TAB_GAP = 6, PATH_TABS_BELOW = 24, ABOUT_WIDTH = 262;
constexpr float BUTTON_HEIGHT = 34, BUTTON_GAP = 10;
constexpr float FARTHEST_SHIFT = 240, LARGEST_ZOOM = 2.5f, ZOOM_PER_NOTCH = 1.15f, DRAG_THRESHOLD = 5, FOCUS_MARGIN = 6, WEB_INSET = 8;

float pushInside(float low, float high, float from, float to) { return low < from ? from - low : high > to ? to - high : 0; }

}  // namespace

void EvolutionMenu::open(ClassId cls) {
    if (cls != cls_) slot_ = 0;
    open_ = true;
    cls_ = cls;
    focus_ = {};
    view_ = {};
    grip_.reset();
    plan_.reset();
    notice_.clear();
}

const AbilityDefinition& EvolutionMenu::ability() const { return *abilityLibrary().find(classDef(cls_).skills[size_t(slot_)].id); }

AbilityBuild EvolutionMenu::planned(const EvolutionProgress& progress) const {
    const AbilityBuild base = owned(progress);
    if (!plan_) return base;
    return ability().merged(base, plan_->onPath(path()));
}

AbilityBuild EvolutionMenu::previewed(const EvolutionProgress& progress) const {
    const AbilityBuild build = planned(progress);
    const bool ready = ability().opens(build, focus_.index) || ability().swaps(build, focus_.index);
    return !build.has(focus_.index) && ready ? ability().choose(build, focus_.index) : build;
}

int EvolutionMenu::pointsLeft(const EvolutionProgress& progress, int level) const {
    const SkillPointManager& points = skillPoints();
    return points.budget(level) - points.spentOn(progress, cls_, path()) - points.cost(ability(), planned(progress)) + points.cost(ability(), owned(progress));
}

NodeState EvolutionMenu::state(EvolutionNode node, const EvolutionProgress& progress, int level) const {
    if (owned(progress).has(node.index)) return NodeState::Owned;
    const AbilityBuild build = planned(progress);
    if (build.has(node.index)) return NodeState::Planned;
    if (ability().swaps(build, node.index)) return NodeState::Swap;
    if (!ability().opens(build, node.index)) return NodeState::Locked;
    return affords(node.index, progress, level) ? NodeState::Open : NodeState::Unaffordable;
}

void EvolutionMenu::selectSlot(int slot) {
    if (slot < 0 || slot >= SKILL_SLOTS || slot == slot_) return;
    slot_ = slot;
    focus_ = {entryNode(path())};
    grip_.reset();
    plan_.reset();
    notice_.clear();
}

void EvolutionMenu::moveWeb(WebView view) {
    const float zoom = std::clamp(view.zoom, 1.0f, LARGEST_ZOOM), farthest = FARTHEST_SHIFT * zoom;
    view_ = {std::clamp(view.x, -farthest, farthest), std::clamp(view.y, -farthest, farthest), zoom};
}

void EvolutionMenu::zoomWeb(float notches, float x, float y, const EvolutionLayout& layout) {
    const float zoom = std::clamp(view_.zoom * std::pow(ZOOM_PER_NOTCH, notches), 1.0f, LARGEST_ZOOM);
    const float growth = zoom / view_.zoom;
    moveWeb({view_.x + (x - layout.centreX) * (1 - growth) / layout.scale, view_.y + (y - layout.centreY) * (1 - growth) / layout.scale, zoom});
    if (dragsWeb()) grip_ = Grip{x, y, view_, true};
}

void EvolutionMenu::grabWeb(float x, float y) { grip_ = Grip{x, y, view_, false}; }

void EvolutionMenu::dragWeb(float x, float y, const EvolutionLayout& layout) {
    if (!grip_) return;
    const float dx = (x - grip_->x) / layout.scale, dy = (y - grip_->y) / layout.scale;
    if (std::hypot(dx, dy) > DRAG_THRESHOLD) grip_->dragged = true;
    if (grip_->dragged) moveWeb({grip_->from.x + dx, grip_->from.y + dy, view_.zoom});
}

std::optional<ScreenPoint> EvolutionMenu::releaseWeb() {
    const std::optional<Grip> grip = std::exchange(grip_, std::nullopt);
    if (!grip || grip->dragged) return std::nullopt;
    return ScreenPoint{grip->x, grip->y};
}

void EvolutionMenu::showFocus(const EvolutionLayout& layout) {
    const HeroBox &node = layout.nodes[size_t(focus_.index)], &web = layout.web;
    const float margin = FOCUS_MARGIN * layout.scale;
    const float dx = pushInside(node.x, node.x + node.w, web.x + margin, web.x + web.w - margin);
    const float dy = pushInside(node.y, node.y + node.h, web.y + margin, web.y + web.h - margin);
    moveWeb({view_.x + dx / layout.scale, view_.y + dy / layout.scale, view_.zoom});
}

void EvolutionMenu::toggle(EvolutionNode node, const EvolutionProgress& progress, int level) {
    focus_ = node;
    notice_.clear();
    if (onlyLooks(progress)) {
        notice_ = evolutionAnswerText(EvolutionAnswer::OtherPath);
        return;
    }
    const AbilityBuild build = planned(progress);
    switch (state(node, progress, level)) {
        case NodeState::Owned: notice_ = evolutionAnswerText(EvolutionAnswer::AlreadyOwned); break;
        case NodeState::Planned: plan_ = ability().merged(owned(progress), build.withoutNode(node.index)); break;
        case NodeState::Open:
        case NodeState::Swap: plan_ = ability().choose(build, node.index); break;
        case NodeState::Unaffordable: notice_ = evolutionAnswerText(EvolutionAnswer::NoPoints); break;
        case NodeState::Locked: planRoute(node, progress, level); break;
    }
}

void EvolutionMenu::planRoute(EvolutionNode node, const EvolutionProgress& progress, int level) {
    if (routeCost(node, progress) > pointsLeft(progress, level)) {
        notice_ = evolutionAnswerText(EvolutionAnswer::NoPoints);
        return;
    }
    plan_ = routeTo(node, progress);
}

std::vector<EvolutionRequest> EvolutionMenu::apply(const EvolutionProgress& progress) {
    if (offersPath(progress)) return {{EvolutionRequest::Kind::ChoosePath, cls_, uint8_t(slot_), uint8_t(path())}};
    std::vector<EvolutionRequest> requests;
    const AbilityBuild to = planned(progress);
    AbilityBuild reached = owned(progress);
    for (bool grew = true; grew;) {
        grew = false;
        for (int n = 0; n < EVOLUTION_NODES; ++n)
            if (to.has(n) && !reached.has(n) && (ability().opens(reached, n) || ability().swaps(reached, n))) {
                reached = ability().choose(reached, n), grew = true;
                requests.push_back({EvolutionRequest::Kind::Invest, cls_, uint8_t(slot_), uint8_t(n)});
            }
    }
    plan_.reset();
    return requests;
}

std::vector<EvolutionRequest> EvolutionMenu::reset(const EvolutionProgress& progress) {
    if (hasPlan(progress)) {
        undo();
        return {};
    }
    if (onlyLooks(progress)) {
        notice_ = evolutionAnswerText(EvolutionAnswer::OtherPath);
        return {};
    }
    return {{EvolutionRequest::Kind::Reset, cls_, uint8_t(slot_), 0}};
}

void EvolutionMenu::step(EvolutionKey key) {
    const int spoke = spokeOfNode(focus_.index), ring = ringOfNode(focus_.index);
    const int first = path() * SPOKES_PER_DIRECTION, last = first + SPOKES_PER_DIRECTION - 1;
    if (key == EvolutionKey::Left) focus_.index = webNode(std::max(first, spoke - 1), ring);
    if (key == EvolutionKey::Right) focus_.index = webNode(std::min(last, spoke + 1), ring);
    if (key == EvolutionKey::Down && ring > 0) focus_.index = webNode(spoke, ring - 1);
    if (key == EvolutionKey::Up && ring + 1 < EVOLUTION_RINGS) focus_.index = webNode(spoke, ring + 1);
}

std::vector<EvolutionRequest> EvolutionMenu::press(EvolutionKey key, const EvolutionProgress& progress, int level) {
    switch (key) {
        case EvolutionKey::Up:
        case EvolutionKey::Down:
        case EvolutionKey::Left:
        case EvolutionKey::Right: step(key); break;
        case EvolutionKey::Next: selectSlot((slot_ + 1) % SKILL_SLOTS); break;
        case EvolutionKey::Previous: selectSlot((slot_ + SKILL_SLOTS - 1) % SKILL_SLOTS); break;
        case EvolutionKey::Confirm: toggle(focus_, progress, level); break;
        case EvolutionKey::Apply: return apply(progress);
        case EvolutionKey::Undo: undo(); break;
        case EvolutionKey::Reset: return reset(progress);
    }
    return {};
}

std::optional<EvolutionNode> EvolutionLayout::nodeAt(float x, float y) const {
    if (!web.contains(x, y)) return std::nullopt;
    for (int n = 0; n < EVOLUTION_NODES; ++n)
        if (nodes[size_t(n)].contains(x, y)) return EvolutionNode{n};
    return std::nullopt;
}

int EvolutionLayout::tabAt(float x, float y) const {
    for (int k = 0; k < SKILL_SLOTS; ++k)
        if (tabs[size_t(k)].contains(x, y)) return k;
    return -1;
}

int EvolutionLayout::pathAt(float x, float y) const {
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        if (paths[size_t(d)].contains(x, y)) return d;
    return -1;
}

const EvolutionButton* EvolutionLayout::buttonAt(float x, float y) const {
    for (const EvolutionButton& b : buttons)
        if (b.box.contains(x, y)) return &b;
    return nullptr;
}

void EvolutionMenu::plan(const AbilityBuild& wanted, const EvolutionProgress& progress, int level) {
    if (onlyLooks(progress)) return;
    const AbilityBuild here = wanted.onPath(path());
    for (bool grew = true; grew;) {
        grew = false;
        for (int n = 0; n < EVOLUTION_NODES; ++n)
            if (here.has(n) && state({n}, progress, level) == NodeState::Open) toggle({n}, progress, level), grew = true;
    }
}

EvolutionLayout evolutionLayout(int width, int height, float unit, WebView view, int paths, int shownPath, bool tiers) {
    const float w = float(width), h = float(height), margin = MARGIN * unit, gap = COLUMN_GAP * unit, pad = PADDING * unit;
    const float innerW = w - 2 * margin, innerH = h - 2 * margin;
    EvolutionLayout L;
    L.tree = {margin, margin, std::floor(innerW * TREE_SHARE), innerH};
    const float rightX = L.tree.x + L.tree.w + gap, rightW = innerW - L.tree.w - gap;
    L.preview = {rightX, margin, rightW, std::floor(innerH * PREVIEW_SHARE)};
    L.details = {rightX, L.preview.y + L.preview.h + gap, rightW, innerH - L.preview.h - gap};

    const float tab = TAB_SIZE * unit, tabGap = TAB_GAP * unit;
    const float tabsW = float(SKILL_SLOTS) * tab + float(SKILL_SLOTS - 1) * tabGap;
    const float tabY = L.tree.y + pad + HEADER_HEIGHT * unit;
    for (int k = 0; k < SKILL_SLOTS; ++k) L.tabs[size_t(k)] = {L.tree.x + (L.tree.w - tabsW) / 2 + float(k) * (tab + tabGap), tabY, tab, tab};

    const float pathTabY = tabY + tab + PATH_TABS_BELOW * unit, pathGap = PATH_TAB_GAP * unit, pathW = (L.tree.w - 2 * pad - float(paths - 1) * pathGap) / float(paths);
    for (int d = 0; d < paths; ++d) L.paths[size_t(d)] = {L.tree.x + pad + float(d) * (pathW + pathGap), pathTabY, pathW, PATH_TAB_HEIGHT * unit};

    const float inset = WEB_INSET * unit, webTop = pathTabY + PATH_TAB_HEIGHT * unit + inset;
    const float top = webTop, bottom = L.tree.y + L.tree.h - FOOTER_HEIGHT * unit - pad;
    const float fit = std::min({unit, (bottom - top) / (NEEDED_ABOVE + NEEDED_BELOW), (L.tree.w - pad - ABOUT_WIDTH * unit) / (2 * NEEDED_BESIDE)});
    L.about = {L.tree.x + pad, webTop + pad / 2, ABOUT_WIDTH * unit, bottom - webTop - pad / 2};
    const float webX = L.about.x + L.about.w + inset;
    L.web = {webX, webTop, L.tree.x + L.tree.w - inset - webX, bottom - webTop};
    L.scale = fit;
    L.centreX = L.web.x + L.web.w / 2 + view.x * fit;
    L.centreY = top + (bottom - top) * NEEDED_ABOVE / (NEEDED_ABOVE + NEEDED_BELOW) + view.y * fit;
    const float drawn = fit * view.zoom;
    L.coreSize = CORE_SIZE * drawn;
    L.coreY = L.centreY + CORE_BELOW * drawn;
    L.nodeSize = MINOR_SIZE * drawn;
    const auto place = [&](int node, float dx, float dy, float size) { L.nodes[size_t(node)] = {L.centreX + dx - size * drawn / 2, L.centreY + dy - size * drawn / 2, size * drawn, size * drawn}; };
    for (int node = shownPath * NODES_PER_DIRECTION; node < (shownPath + 1) * NODES_PER_DIRECTION; ++node) {
        const float lane = float(spokeOfNode(node) % SPOKES_PER_DIRECTION - RANK_SPOKE) * LANE_WIDTH;
        const float below = FIRST_RING_BELOW - RING_STEP * float(ringOfNode(node));
        const bool key = tiers ? isKeyTier(ringOfNode(node)) : isRankNode(node), answer = tiers ? isAnswerTier(ringOfNode(node)) : isEffectNode(node);
        const float size = key ? RANK_SIZE : answer ? NOTABLE_SIZE : MINOR_SIZE;
        place(node, lane * drawn, below * drawn, size);
    }

    constexpr std::array<EvolutionButton, 3> BUTTONS{{{{}, EvolutionKey::Apply, "R", "Einbauen"}, {{}, EvolutionKey::Undo, "Q", "Plan verwerfen"}, {{}, EvolutionKey::Reset, "X", "Zuruecksetzen"}}};
    const float buttonGap = BUTTON_GAP * unit, buttonW = (L.tree.w - 2 * pad - 2 * buttonGap) / 3;
    for (size_t k = 0; k < BUTTONS.size(); ++k) {
        L.buttons[k] = BUTTONS[k];
        L.buttons[k].box = {L.tree.x + pad + float(k) * (buttonW + buttonGap), L.tree.y + L.tree.h - pad - BUTTON_HEIGHT * unit, buttonW, BUTTON_HEIGHT * unit};
    }
    return L;
}

}  // namespace game
