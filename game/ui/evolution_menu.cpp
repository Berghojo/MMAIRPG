#include "game/ui/evolution_menu.hpp"

#include <algorithm>
#include <cmath>

namespace game {

namespace {
constexpr float MARGIN = 28, COLUMN_GAP = 18, PADDING = 22;
constexpr float TREE_SHARE = 0.47f, PREVIEW_SHARE = 0.46f;
constexpr float HEADER_HEIGHT = 66, TAB_SIZE = 62, TAB_GAP = 14, FOOTER_HEIGHT = 56;
constexpr float CORE_SIZE = 104, NODE_SIZE = 62, FIRST_NODE = 124, NODE_STEP = 88;
constexpr float NEEDED_ABOVE = 366, NEEDED_BELOW = 246, NEEDED_BESIDE = 330;
constexpr float BUTTON_HEIGHT = 34, BUTTON_GAP = 10;
}  // namespace

void EvolutionMenu::open(ClassId cls) {
    if (cls != cls_) slot_ = 0;
    open_ = true;
    cls_ = cls;
    focus_ = {};
    plan_.reset();
    notice_.clear();
}

const AbilityDefinition& EvolutionMenu::ability() const { return *abilityLibrary().find(classDef(cls_).skills[size_t(slot_)].id); }

AbilityBuild EvolutionMenu::planned(const EvolutionProgress& progress) const {
    const AbilityBuild base = owned(progress);
    if (!plan_) return base;
    AbilityBuild out = base;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) out = out.with(d, std::max(base.rank(d), plan_->rank(d)));
    return out;
}

AbilityBuild EvolutionMenu::previewed(const EvolutionProgress& progress) const {
    const AbilityBuild build = planned(progress);
    return focus_.rank == build.rank(focus_.direction) + 1 ? build.with(focus_.direction, focus_.rank) : build;
}

int EvolutionMenu::pointsLeft(const EvolutionProgress& progress, int level) const {
    const SkillPointManager& points = skillPoints();
    return points.available(progress, cls_, level) - points.cost(planned(progress)) + points.cost(owned(progress));
}

NodeState EvolutionMenu::state(EvolutionNode node, const EvolutionProgress& progress, int level) const {
    if (node.rank <= owned(progress).rank(node.direction)) return NodeState::Owned;
    const int reached = planned(progress).rank(node.direction);
    if (node.rank <= reached) return NodeState::Planned;
    if (node.rank > reached + 1) return NodeState::Locked;
    return pointsLeft(progress, level) >= skillPoints().rankCost(node.rank) ? NodeState::Open : NodeState::Unaffordable;
}

void EvolutionMenu::selectSlot(int slot) {
    if (slot < 0 || slot >= SKILL_SLOTS || slot == slot_) return;
    slot_ = slot;
    focus_ = {};
    plan_.reset();
    notice_.clear();
}

void EvolutionMenu::toggle(EvolutionNode node, const EvolutionProgress& progress, int level) {
    focus_ = node;
    notice_.clear();
    const AbilityBuild build = planned(progress);
    switch (state(node, progress, level)) {
        case NodeState::Owned: notice_ = evolutionAnswerText(EvolutionAnswer::AlreadyOwned); break;
        case NodeState::Planned: plan_ = build.with(node.direction, node.rank - 1); break;
        case NodeState::Open: plan_ = build.with(node.direction, node.rank); break;
        case NodeState::Unaffordable: notice_ = evolutionAnswerText(EvolutionAnswer::NoPoints); break;
        case NodeState::Locked: notice_ = evolutionAnswerText(EvolutionAnswer::MissingRank); break;
    }
}

std::vector<EvolutionRequest> EvolutionMenu::apply(const EvolutionProgress& progress) {
    std::vector<EvolutionRequest> requests;
    const AbilityBuild from = owned(progress), to = planned(progress);
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        for (int r = from.rank(d) + 1; r <= to.rank(d); ++r) requests.push_back({EvolutionRequest::Kind::Invest, cls_, uint8_t(slot_), uint8_t(d), uint8_t(r)});
    plan_.reset();
    return requests;
}

std::vector<EvolutionRequest> EvolutionMenu::reset(const EvolutionProgress& progress) {
    if (hasPlan(progress)) {
        undo();
        return {};
    }
    return {{EvolutionRequest::Kind::Reset, cls_, uint8_t(slot_), 0, 1}};
}

std::vector<EvolutionRequest> EvolutionMenu::press(EvolutionKey key, const EvolutionProgress& progress, int level) {
    const auto turn = [&](int by) { focus_.direction = (focus_.direction + by + EVOLUTION_DIRECTIONS) % EVOLUTION_DIRECTIONS; };
    switch (key) {
        case EvolutionKey::Up: focus_.rank = std::min(focus_.rank + 1, EVOLUTION_RANKS); break;
        case EvolutionKey::Down: focus_.rank = std::max(focus_.rank - 1, 1); break;
        case EvolutionKey::Left: turn(-1); break;
        case EvolutionKey::Right: turn(1); break;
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
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        for (int r = 0; r < EVOLUTION_RANKS; ++r)
            if (nodes[size_t(d)][size_t(r)].contains(x, y)) return EvolutionNode{d, r + 1};
    return std::nullopt;
}

int EvolutionLayout::tabAt(float x, float y) const {
    for (int k = 0; k < SKILL_SLOTS; ++k)
        if (tabs[size_t(k)].contains(x, y)) return k;
    return -1;
}

const EvolutionButton* EvolutionLayout::buttonAt(float x, float y) const {
    for (const EvolutionButton& b : buttons)
        if (b.box.contains(x, y)) return &b;
    return nullptr;
}

float evolutionBranchAngle(int direction) {
    constexpr float THIRD_OF_A_TURN = 2 * mm::PI / float(EVOLUTION_DIRECTIONS);
    return float(direction) * THIRD_OF_A_TURN;
}

void EvolutionMenu::plan(AbilityBuild wanted, const EvolutionProgress& progress, int level) {
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        for (int r = 1; r <= wanted.rank(d); ++r)
            if (state({d, r}, progress, level) == NodeState::Open) toggle({d, r}, progress, level);
}

EvolutionLayout evolutionLayout(int width, int height, float unit) {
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

    const float top = tabY + tab + pad, bottom = L.tree.y + L.tree.h - FOOTER_HEIGHT * unit - pad;
    const float fit = std::min({unit, (bottom - top) / (NEEDED_ABOVE + NEEDED_BELOW), L.tree.w / (2 * NEEDED_BESIDE)});
    L.centreX = L.tree.x + L.tree.w / 2;
    L.centreY = top + (bottom - top) * NEEDED_ABOVE / (NEEDED_ABOVE + NEEDED_BELOW);
    L.coreSize = CORE_SIZE * fit;
    L.nodeSize = NODE_SIZE * fit;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        for (int r = 0; r < EVOLUTION_RANKS; ++r) {
            const float angle = evolutionBranchAngle(d), reach = (FIRST_NODE + NODE_STEP * float(r)) * fit;
            L.nodes[size_t(d)][size_t(r)] = {L.centreX + std::sin(angle) * reach - L.nodeSize / 2, L.centreY - std::cos(angle) * reach - L.nodeSize / 2, L.nodeSize, L.nodeSize};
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
