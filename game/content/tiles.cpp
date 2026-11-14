#include "game/content/tiles.hpp"

namespace game {
using mm::Shape;

TileIds registerTiles(mm::TileRegistry& reg) {
    const mm::TileLight torch{.color = 0xffa04a, .radius = 8, .intensity = 1.6f, .flicker = 1};
    TileIds T{};
    // clang-format off
    T.VOID = reg.add({.name = "void", .sprite = "void", .solid = true, .opaque = true, .mapColor = 0x000000});
    T.GRASS = reg.add({.name = "grass", .sprite = "grass", .jitter = 0.06f, .mapColor = 0x4f8f3c,
                       .side = "grass_side", .sideLower = "dirt"});
    T.TALL_GRASS = reg.add({.name = "tall_grass", .sprite = "tallgrass", .under = "grass", .mapColor = 0x5a9a44, .shape = Shape::Cross});
    T.FLOWERS = reg.add({.name = "flowers", .sprite = "flowers", .under = "grass", .mapColor = 0x6a9a4a, .shape = Shape::Cross});
    T.DIRT = reg.add({.name = "dirt", .sprite = "dirt", .jitter = 0.06f, .mapColor = 0x80603e});
    T.SAND = reg.add({.name = "sand", .sprite = "sand", .jitter = 0.04f, .mapColor = 0xd9c58c});
    T.WATER = reg.add({.name = "water", .sprite = "water", .solid = true, .animated = true, .liquid = true, .mapColor = 0x2e6db4,
                       .shape = Shape::Liquid, .top = "sand"});
    T.DEEP_WATER = reg.add({.name = "deep_water", .sprite = "deepwater", .solid = true, .animated = true, .liquid = true, .mapColor = 0x1d4785,
                            .shape = Shape::Liquid, .top = "sand", .tint = 0xb0b8c8});
    // trees cast shadows but do not block sight (no black FOV holes in meadows)
    T.TREE = reg.add({.name = "tree", .sprite = "tree", .solid = true, .shadow = true, .under = "grass", .mapColor = 0x2c6a2e,
                      .shape = Shape::Model, .model = "tree"});
    T.PINE = reg.add({.name = "pine", .sprite = "pine", .solid = true, .shadow = true, .under = "grass", .mapColor = 0x24583a,
                      .shape = Shape::Model, .model = "pine"});
    T.ROCK_FLOOR = reg.add({.name = "rock_floor", .sprite = "rockfloor", .jitter = 0.08f, .mapColor = 0x5d5751, .side = "rockwall_face"});
    T.ROCK_WALL = reg.add({.name = "rock_wall", .sprite = "rockwall_top", .solid = true, .opaque = true, .face = "rockwall_face", .mapColor = 0x34302c,
                           .shape = Shape::Wall, .top = "rockwall_top", .side = "rockwall_face", .wallHeight = 3});
    T.CRYSTAL = reg.add({.name = "crystal", .sprite = "crystal", .solid = true, .animated = true, .under = "rock_floor",
                         .light = mm::TileLight{.color = 0x5ad8ff, .radius = 6, .intensity = 1.4f, .flicker = 0.2f}, .mapColor = 0x5ad8ff,
                         .shape = Shape::Cross, .emissive = 1.5f});
    T.LAVA = reg.add({.name = "lava", .sprite = "lava", .solid = true, .animated = true, .liquid = true,
                      .light = mm::TileLight{.color = 0xff6a1a, .radius = 5, .intensity = 1.2f, .flicker = 0.35f}, .mapColor = 0xd04a16,
                      .shape = Shape::Liquid, .emissive = 2.5f});
    T.STONE_FLOOR = reg.add({.name = "stone_floor", .sprite = "stonefloor", .jitter = 0.05f, .mapColor = 0x8c8579, .sideLower = "dirt"});
    T.STONE_WALL = reg.add({.name = "stone_wall", .sprite = "stonewall_top", .solid = true, .opaque = true, .face = "stonewall_face", .mapColor = 0x56525a,
                            .shape = Shape::Wall, .side = "stonewall_face", .wallHeight = 2});
    T.WALL_TORCH = reg.add({.name = "wall_torch", .sprite = "stonewall_top", .solid = true, .opaque = true, .animated = true,
                            .face = "stonewall_torch", .light = torch, .mapColor = 0xffa04a,
                            .shape = Shape::Wall, .side = "stonewall_face", .wallHeight = 2, .model = "wall_torch"});
    T.TORCH = reg.add({.name = "torch", .sprite = "torch", .solid = true, .animated = true, .under = "auto", .light = torch, .mapColor = 0xffa04a,
                       .shape = Shape::Model, .model = "torch"});
    T.BONES = reg.add({.name = "bones", .sprite = "bones", .under = "rock_floor", .mapColor = 0x6d6761, .shape = Shape::Decal});
    // clang-format on
    reg.defaultGround = T.DIRT;
    return T;
}

}  // namespace game
