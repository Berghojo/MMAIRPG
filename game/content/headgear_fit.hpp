#pragma once
#include <vector>

#include "engine/render/mesh.hpp"

namespace game {

/** How far a surface is away from the middle of the head, by direction. */
class DirectionalDepth {
public:
    static constexpr int COLUMNS = 128, ROWS = 64;
    static constexpr float NOTHING = 1e9f;

    explicit DirectionalDepth(mm::Vec3 middle) : middle_(middle), depth_(size_t(COLUMNS * ROWS), NOTHING) {}
    void add(const mm::MeshData& mesh);
    float towards(mm::Vec3 position) const { return depth_[cellOf(position - middle_)]; }
    float at(int column, int row) const { return depth_[size_t(row * COLUMNS + column)]; }
    static mm::Vec3 direction(int column, int row);
    mm::Vec3 middle() const { return middle_; }

private:
    static size_t cellOf(mm::Vec3 fromMiddle);
    void addPoint(mm::Vec3 position);

    mm::Vec3 middle_;
    std::vector<float> depth_;
};

/** What a head wears: `cover` goes over the hair, `mask` lies on the face. */
struct HeadCover {
    const DirectionalDepth* cover = nullptr;
    const DirectionalDepth* mask = nullptr;
    /** The cover hides the whole face: nothing of the head may show through it. */
    bool closed = false;
};

/** Scale round the middle of the head that takes the air out between headgear and skull (never above 1); `up` only lowers what lies above the middle, except for a closed helmet. */
struct HeadgearFit {
    mm::Vec3 middle;
    float across = 1, along = 1, up = 1;
    /** A closed helmet shrinks below the middle too. */
    bool wholeHelmet = false;

    void apply(mm::MeshData& gear) const;
};
HeadgearFit tightenedOnto(const DirectionalDepth& skull, const DirectionalDepth& gear);
/** True for helmets and masks that hide the whole face. */
bool closesTheFace(const DirectionalDepth& gear);
/** A closed helmet takes the place of the head instead of standing around it: scaled evenly, so that round parts stay round, and as large as the bare head. */
HeadgearFit inPlaceOfTheHead(const DirectionalDepth& skull, const DirectionalDepth& gear);

/** Presses hair that would poke through the headgear back under it and drops what sticks out too far. */
void tuckHairUnder(const DirectionalDepth& gear, mm::MeshData& hair);

/** Presses the face flat behind a mask or helmet that lies on it. */
void pressFaceBehind(const DirectionalDepth& gear, mm::MeshData& face);

/** Drops whatever would poke through a closed helmet; ears (behind the middle and farther out than `earsFrom`) stay. */
void hideHeadUnder(const DirectionalDepth& helmet, float earsFrom, mm::MeshData& head);

/** Drops the skin of the nape where a thick neck would poke through the collar of a closed helmet. */
void hideNapeUnder(const DirectionalDepth& helmet, mm::MeshData& skin);

/** Drops ears (skin farther than `sideways` from the middle line) where they would poke through the headgear. */
void hideEarsUnder(const DirectionalDepth& gear, float sideways, mm::MeshData& skin);

}  // namespace game
