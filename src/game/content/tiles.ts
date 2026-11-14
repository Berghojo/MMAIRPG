import type { TileRegistry } from '../../engine';

const TORCH_LIGHT = { color: 0xffa04a, radius: 8, intensity: 1.25, flicker: 1 };

/** Registers all tile types. Order defines the byte ids stored in chunks - append only! */
export function registerTiles(reg: TileRegistry) {
  const T = {
    VOID: reg.register({ name: 'void', sprite: 'void', solid: true, opaque: true, mapColor: 0x000000 }),
    GRASS: reg.register({ name: 'grass', sprite: 'grass', jitter: 0.06, mapColor: 0x4f8f3c }),
    TALL_GRASS: reg.register({ name: 'tall_grass', sprite: 'tallgrass', under: 'grass', mapColor: 0x5a9a44 }),
    FLOWERS: reg.register({ name: 'flowers', sprite: 'flowers', under: 'grass', mapColor: 0x6a9a4a }),
    DIRT: reg.register({ name: 'dirt', sprite: 'dirt', jitter: 0.06, mapColor: 0x80603e }),
    SAND: reg.register({ name: 'sand', sprite: 'sand', jitter: 0.04, mapColor: 0xd9c58c }),
    WATER: reg.register({ name: 'water', sprite: 'water', animated: true, solid: true, liquid: true, mapColor: 0x2e6db4 }),
    DEEP_WATER: reg.register({ name: 'deep_water', sprite: 'deepwater', animated: true, solid: true, liquid: true, mapColor: 0x1d4785 }),
    TREE: reg.register({ name: 'tree', sprite: 'tree', under: 'grass', solid: true, shadow: true, mapColor: 0x2c6a2e }),
    PINE: reg.register({ name: 'pine', sprite: 'pine', under: 'grass', solid: true, shadow: true, mapColor: 0x24583a }),
    ROCK_FLOOR: reg.register({ name: 'rock_floor', sprite: 'rockfloor', jitter: 0.08, mapColor: 0x5d5751 }),
    ROCK_WALL: reg.register({ name: 'rock_wall', sprite: 'rockwall_top', face: 'rockwall_face', solid: true, opaque: true, mapColor: 0x34302c }),
    CRYSTAL: reg.register({
      name: 'crystal', sprite: 'crystal', animated: true, under: 'rock_floor', solid: true,
      light: { color: 0x5ad8ff, radius: 6, intensity: 1.1, flicker: 0.2 }, mapColor: 0x5ad8ff,
    }),
    LAVA: reg.register({
      name: 'lava', sprite: 'lava', animated: true, solid: true, liquid: true,
      light: { color: 0xff6a1a, radius: 4, intensity: 0.9, flicker: 0.35 }, mapColor: 0xd04a16,
    }),
    STONE_FLOOR: reg.register({ name: 'stone_floor', sprite: 'stonefloor', jitter: 0.05, mapColor: 0x8c8579 }),
    STONE_WALL: reg.register({ name: 'stone_wall', sprite: 'stonewall_top', face: 'stonewall_face', solid: true, opaque: true, mapColor: 0x56525a }),
    WALL_TORCH: reg.register({
      name: 'wall_torch', sprite: 'stonewall_top', face: 'stonewall_torch', animated: true, solid: true, opaque: true,
      light: TORCH_LIGHT, mapColor: 0xffa04a,
    }),
    TORCH: reg.register({ name: 'torch', sprite: 'torch', animated: true, under: 'auto', solid: true, light: TORCH_LIGHT, mapColor: 0xffa04a }),
    BONES: reg.register({ name: 'bones', sprite: 'bones', under: 'rock_floor', mapColor: 0x6d6761 }),
  };
  reg.defaultGround = T.DIRT;
  return T;
}

export type TileIds = ReturnType<typeof registerTiles>;
