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
    int index = 0;
    bool operator==(const EvolutionNode&) const = default;
};

enum class NodeState : uint8_t { Owned, Planned, Open, Unaffordable, Locked };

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

    AbilityBuild owned(const EvolutionProgress& progress) const { return progress.of(cls_, slot_); }
    AbilityBuild planned(const EvolutionProgress& progress) const;
    /** What the preview performs: the plan, and the focused rank too when it is the next one. */
    AbilityBuild previewed(const EvolutionProgress& progress) const;
    int pointsLeft(const EvolutionProgress& progress, int level) const;
    NodeState state(EvolutionNode node, const EvolutionProgress& progress, int level) const;
    bool hasPlan(const EvolutionProgress& progress) const { return !(planned(progress) == owned(progress)); }

    void selectSlot(int slot);
    void focusOn(EvolutionNode node) { focus_ = node; }
    AbilityBuild routeTo(EvolutionNode node, const EvolutionProgress& progress) const { return skillPoints().route(ability(), planned(progress), node.index); }
    int routeCost(EvolutionNode node, const EvolutionProgress& progress) const { return skillPoints().cost(routeTo(node, progress)) - skillPoints().cost(planned(progress)); }
    /** Plans the node when it is the next rank, takes it back when it is planned, else says why not. */
    void toggle(EvolutionNode node, const EvolutionProgress& progress, int level);
    bool affords(int index, const EvolutionProgress& progress, int level) const { return pointsLeft(progress, level) >= skillPoints().nodeCost(index); }
    /** Plans as much of `wanted` as the points allow. */
    void plan(AbilityBuild wanted, const EvolutionProgress& progress, int level);
    std::vector<EvolutionRequest> press(EvolutionKey key, const EvolutionProgress& progress, int level);
    std::vector<EvolutionRequest> apply(const EvolutionProgress& progress);
    std::vector<EvolutionRequest> reset(const EvolutionProgress& progress);
    void undo() { plan_.reset(); }

private:
    void step(EvolutionKey key);
    void planRoute(EvolutionNode node, const EvolutionProgress& progress, int level);
    bool open_ = false;
    ClassId cls_ = ClassId::Schuetze;
    int slot_ = 0;
    EvolutionNode focus_;
    std::optional<AbilityBuild> plan_;
    std::string notice_;
};

struct EvolutionButton {
    HeroBox box;
    EvolutionKey action;
    const char* key;
    const char* label;
};

struct EvolutionLayout {
    HeroBox tree, preview, details;
    std::array<HeroBox, SKILL_SLOTS> tabs{};
    std::array<EvolutionButton, 3> buttons{};
    float centreX = 0, centreY = 0, coreSize = 0, nodeSize = 0;
    std::array<HeroBox, EVOLUTION_NODES> nodes{};

    std::optional<EvolutionNode> nodeAt(float x, float y) const;
    int tabAt(float x, float y) const;
    const EvolutionButton* buttonAt(float x, float y) const;
};

/** Angle in which a direction leaves the core, clockwise from straight up. */
float evolutionBranchAngle(int direction);
float evolutionSpokeAngle(int spoke);
EvolutionLayout evolutionLayout(int width, int height, float unit);

}  // namespace game
