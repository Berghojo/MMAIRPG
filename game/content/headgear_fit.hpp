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
};

/** Horizontal scale round the middle of the head that takes the air out between headgear and skull (never above 1). */
struct HeadgearFit {
    mm::Vec3 middle;
    float across = 1, along = 1;

    void apply(mm::MeshData& gear) const;
};
HeadgearFit tightenedOnto(const DirectionalDepth& skull, const DirectionalDepth& gear);

/** Presses hair that would poke through the headgear back under it and drops what sticks out too far. */
void tuckHairUnder(const DirectionalDepth& gear, mm::MeshData& hair);

/** Presses the face flat behind a mask or helmet that lies on it. */
void pressFaceBehind(const DirectionalDepth& gear, mm::MeshData& face);

/** Drops ears (skin farther than `sideways` from the middle line) where they would poke through the headgear. */
void hideEarsUnder(const DirectionalDepth& gear, float sideways, mm::MeshData& skin);

}  // namespace game
