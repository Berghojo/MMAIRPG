#include "game/content/tiles.hpp"

namespace game {

TileIds registerTiles(mm::TileRegistry& reg) {
    const mm::TileLight torch{.color = 0xffa04a, .radius = 8, .intensity = 1.25f, .flicker = 1};
    TileIds T{};
    T.VOID = reg.add({.name = "void", .sprite = "void", .solid = true, .opaque = true, .mapColor = 0x000000});
    T.GRASS = reg.add({.name = "grass", .sprite = "grass", .jitter = 0.06f, .mapColor = 0x4f8f3c});
    T.TALL_GRASS = reg.add({.name = "tall_grass", .sprite = "tallgrass", .under = "grass", .mapColor = 0x5a9a44});
    T.FLOWERS = reg.add({.name = "flowers", .sprite = "flowers", .under = "grass", .mapColor = 0x6a9a4a});
    T.DIRT = reg.add({.name = "dirt", .sprite = "dirt", .jitter = 0.06f, .mapColor = 0x80603e});
    T.SAND = reg.add({.name = "sand", .sprite = "sand", .jitter = 0.04f, .mapColor = 0xd9c58c});
    T.WATER = reg.add({.name = "water", .sprite = "water", .solid = true, .animated = true, .liquid = true, .mapColor = 0x2e6db4});
    T.DEEP_WATER = reg.add({.name = "deep_water", .sprite = "deepwater", .solid = true, .animated = true, .liquid = true, .mapColor = 0x1d4785});
    // trees cast light shadows but do not block sight (no black FOV holes in meadows)
    T.TREE = reg.add({.name = "tree", .sprite = "tree", .solid = true, .shadow = true, .under = "grass", .mapColor = 0x2c6a2e});
    T.PINE = reg.add({.name = "pine", .sprite = "pine", .solid = true, .shadow = true, .under = "grass", .mapColor = 0x24583a});
    T.ROCK_FLOOR = reg.add({.name = "rock_floor", .sprite = "rockfloor", .jitter = 0.08f, .mapColor = 0x5d5751});
    T.ROCK_WALL = reg.add({.name = "rock_wall", .sprite = "rockwall_top", .solid = true, .opaque = true, .face = "rockwall_face", .mapColor = 0x34302c});
    T.CRYSTAL = reg.add({.name = "crystal", .sprite = "crystal", .solid = true, .animated = true, .under = "rock_floor",
                         .light = mm::TileLight{.color = 0x5ad8ff, .radius = 6, .intensity = 1.1f, .flicker = 0.2f}, .mapColor = 0x5ad8ff});
    T.LAVA = reg.add({.name = "lava", .sprite = "lava", .solid = true, .animated = true, .liquid = true,
                      .light = mm::TileLight{.color = 0xff6a1a, .radius = 4, .intensity = 0.9f, .flicker = 0.35f}, .mapColor = 0xd04a16});
    T.STONE_FLOOR = reg.add({.name = "stone_floor", .sprite = "stonefloor", .jitter = 0.05f, .mapColor = 0x8c8579});
    T.STONE_WALL = reg.add({.name = "stone_wall", .sprite = "stonewall_top", .solid = true, .opaque = true, .face = "stonewall_face", .mapColor = 0x56525a});
    T.WALL_TORCH = reg.add({.name = "wall_torch", .sprite = "stonewall_top", .solid = true, .opaque = true, .animated = true,
                            .face = "stonewall_torch", .light = torch, .mapColor = 0xffa04a});
    T.TORCH = reg.add({.name = "torch", .sprite = "torch", .solid = true, .animated = true, .under = "auto", .light = torch, .mapColor = 0xffa04a});
    T.BONES = reg.add({.name = "bones", .sprite = "bones", .under = "rock_floor", .mapColor = 0x6d6761});
    reg.defaultGround = T.DIRT;
    return T;
}

}  // namespace game
