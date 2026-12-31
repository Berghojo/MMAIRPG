#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "game/sim/skill_points.hpp"
#include "game/ui/hero_menu.hpp"

namespace game {

enum class EvolutionKey : uint8_t { Up, Down, Left, Right, Next, Previous, Confirm, Apply, Undo, Reset };

struct EvolutionNode {
    int index = entryNode(0);
    bool operator==(const EvolutionNode&) const = default;
};

/** How far the web is dragged from its resting place, in 1080p pixels at full size, and how much it is enlarged. */
struct WebView {
    float x = 0, y = 0, zoom = 1;
    bool operator==(const WebView&) const = default;
};

struct ScreenPoint {
    float x = 0, y = 0;
};

struct EvolutionLayout;

enum class NodeState : uint8_t { Owned, Planned, Open, Swap, Unaffordable, Locked };

/** State of the evolution window: which ability and node are looked at and which ranks are planned but not yet asked for.
 *  Nothing here changes the hero: apply() and reset() hand out requests, the simulation decides. */
class EvolutionMenu {
public:
    bool isOpen() const { return open_; }
    void open(ClassId cls);
    void close() { open_ = false; }

    ClassId cls() const { return cls_; }
    int slot() const { return slot_; }
    EvolutionNode focus() const { return focus_; }
    const AbilityDefinition& ability() const;
    const std::string& notice() const { return notice_; }
    void say(const std::string& notice) { notice_ = notice; }

    /** The path the window shows; the focused node lies on it. */
    int path() const { return directionOfNode(focus_.index); }
    void showPath(int path) { focus_.index = entryNode(path), notice_.clear(); }
    /** The hero walks another path: this one can be looked at, but not built. */
    bool onlyLooks(const EvolutionProgress& progress) const { return progress.path(cls_) != NO_PATH && progress.path(cls_) != path(); }
    /** The apply button chooses the shown path instead of building a plan. */
    bool offersPath(const EvolutionProgress& progress) const { return progress.path(cls_) != path() && !hasPlan(progress); }
    AbilityBuild owned(const EvolutionProgress& progress) const { return progress.stored(ability(), path()); }
    AbilityBuild planned(const EvolutionProgress& progress) const;
    /** What the preview performs: the plan, and the focused rank too when it is the next one. */
    AbilityBuild previewed(const EvolutionProgress& progress) const;
    int pointsLeft(const EvolutionProgress& progress, int level) const;
    NodeState state(EvolutionNode node, const EvolutionProgress& progress, int level) const;
    bool hasPlan(const EvolutionProgress& progress) const { return !(planned(progress) == owned(progress)); }

    void selectSlot(int slot);
    void focusOn(EvolutionNode node) { focus_ = node; }
    AbilityBuild routeTo(EvolutionNode node, const EvolutionProgress& progress) const { return skillPoints().route(ability(), planned(progress), node.index); }
    int routeCost(EvolutionNode node, const EvolutionProgress& progress) const { return skillPoints().cost(ability(), routeTo(node, progress)) - skillPoints().cost(ability(), planned(progress)); }
    /** Plans the node when it is the next rank, takes it back when it is planned, else says why not. */
    void toggle(EvolutionNode node, const EvolutionProgress& progress, int level);
    /** Whether the path looked at is built tier by tier, with one of three choices on each. */
    bool tiered() const { return ability().directions[size_t(path())].tiered; }
    bool affords(int index, const EvolutionProgress& progress, int level) const { return pointsLeft(progress, level) >= (ability().swaps(planned(progress), index) ? 0 : skillPoints().nodeCost(ability(), index)); }
    /** Plans as much of `wanted` as the points allow. */
    void plan(const AbilityBuild& wanted, const EvolutionProgress& progress, int level);
    std::vector<EvolutionRequest> press(EvolutionKey key, const EvolutionProgress& progress, int level);
    std::vector<EvolutionRequest> apply(const EvolutionProgress& progress);
    std::vector<EvolutionRequest> reset(const EvolutionProgress& progress);
    void undo() { plan_.reset(); }

    WebView view() const { return view_; }
    void moveWeb(WebView view);
    /** Turns of the wheel over the web; the point under the pointer stays where it is. */
    void zoomWeb(float notches, float x, float y, const EvolutionLayout& layout);
    /** A press on the web either becomes a drag or, when let go in place, a click. */
    void grabWeb(float x, float y);
    void dragWeb(float x, float y, const EvolutionLayout& layout);
    bool holdsWeb() const { return grip_.has_value(); }
    bool dragsWeb() const { return grip_ && grip_->dragged; }
    /** Lets go; the point to click on when the web was not dragged. */
    std::optional<ScreenPoint> releaseWeb();
    /** Moves the web just far enough that the focused node is in view. */
    void showFocus(const EvolutionLayout& layout);

private:
    void step(EvolutionKey key);
    void planRoute(EvolutionNode node, const EvolutionProgress& progress, int level);
    struct Grip {
        float x = 0, y = 0;
        WebView from;
        bool dragged = false;
    };
    bool open_ = false;
    ClassId cls_ = ClassId::Schuetze;
    int slot_ = 0;
    EvolutionNode focus_;
    std::optional<AbilityBuild> plan_;
    std::string notice_;
    WebView view_;
    std::optional<Grip> grip_;
};

struct EvolutionButton {
    HeroBox box;
    EvolutionKey action;
    const char* key;
    const char* label;
};

struct EvolutionLayout {
    HeroBox tree, web, about, preview, details;
    std::array<HeroBox, SKILL_SLOTS> tabs{};
    std::array<HeroBox, EVOLUTION_DIRECTIONS> paths{};
    std::array<EvolutionButton, 3> buttons{};
    float centreX = 0, centreY = 0, coreY = 0, scale = 1, coreSize = 0, nodeSize = 0;
    std::array<HeroBox, EVOLUTION_NODES> nodes{};

    std::optional<EvolutionNode> nodeAt(float x, float y) const;
    int tabAt(float x, float y) const;
    int pathAt(float x, float y) const;
    const EvolutionButton* buttonAt(float x, float y) const;
};

EvolutionLayout evolutionLayout(int width, int height, float unit, WebView view = {}, int paths = FIRST_DIRECTIONS, int shownPath = 0, bool tiers = false);

}  // namespace game
