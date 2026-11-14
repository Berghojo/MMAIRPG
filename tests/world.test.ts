import { describe, expect, it } from 'vitest';
import { CHUNK_SIZE, FieldOfView, SpriteAtlas, TileRegistry, World } from '../src/engine';
import { buildAtlas } from '../src/game/content/art';
import { registerTiles } from '../src/game/content/tiles';
import { OverworldGenerator, findSpawn } from '../src/game/content/worldgen';

function makeWorld(seed: number) {
  const reg = new TileRegistry();
  const T = registerTiles(reg);
  return { world: new World(reg, new OverworldGenerator(seed, T)), T, reg };
}

describe('World generation', () => {
  it('produces identical chunks for the same seed (server/client agreement)', () => {
    const a = makeWorld(99).world;
    const b = makeWorld(99).world;
    for (const [cx, cy] of [[0, 0], [-3, 7], [12, -5], [-40, -40]]) {
      expect(a.getChunk(cx, cy).tiles).toEqual(b.getChunk(cx, cy).tiles);
      expect(a.getChunk(cx, cy).roof).toEqual(b.getChunk(cx, cy).roof);
    }
  });

  it('differs between seeds', () => {
    expect(makeWorld(1).world.getChunk(0, 0).tiles).not.toEqual(makeWorld(2).world.getChunk(0, 0).tiles);
  });

  it('generates a varied landscape with every major biome nearby', () => {
    const { world, T } = makeWorld(1337);
    const counts = new Map<number, number>();
    for (let cy = -8; cy < 8; cy++)
      for (let cx = -8; cx < 8; cx++) for (const t of world.getChunk(cx, cy).tiles) counts.set(t, (counts.get(t) ?? 0) + 1);
    for (const t of [T.GRASS, T.WATER, T.SAND, T.ROCK_WALL, T.ROCK_FLOOR, T.TREE, T.STONE_WALL]) expect(counts.get(t) ?? 0).toBeGreaterThan(0);
  });

  it('keeps modifications across chunk unload/reload (seed + diffs)', () => {
    const { world, T } = makeWorld(5);
    world.setTile(10, 10, T.TORCH);
    world.setTile(-33, 70, T.STONE_WALL);
    world.markExplored(10, 10);
    expect(world.unloadFar(1000, 1000, 1)).toBeGreaterThan(0);
    expect(world.loadedChunks).toBe(0);
    expect(world.getTile(10, 10)).toBe(T.TORCH);
    expect(world.getTile(-33, 70)).toBe(T.STONE_WALL);
    expect(world.isExplored(10, 10)).toBe(true);
    expect(world.allChanges()).toHaveLength(2);
  });

  it('handles negative coordinates across chunk borders', () => {
    const { world, T } = makeWorld(5);
    world.setTile(-1, -1, T.LAVA);
    expect(world.getChunk(-1, -1).get(CHUNK_SIZE - 1, CHUNK_SIZE - 1)).toBe(T.LAVA);
    expect(world.getTile(-1, -1)).toBe(T.LAVA);
  });

  it('bumps the neighbour chunk version when a border tile changes', () => {
    const { world, T } = makeWorld(5);
    const above = world.getChunk(0, -1);
    const v = above.version;
    world.setTile(4, 0, T.STONE_WALL === world.getTile(4, 0) ? T.GRASS : T.STONE_WALL);
    expect(above.version).toBe(v + 1);
  });

  it('finds a walkable, open-air spawn', () => {
    const { world } = makeWorld(1337);
    const s = findSpawn(world);
    expect(world.isSolid(s.x, s.y)).toBe(false);
  });
});

describe('FieldOfView', () => {
  const grid = (rows: string[]) => (x: number, y: number) => rows[y]?.[x] === '#' || rows[y] === undefined || rows[y][x] === undefined;

  it('sees an open room fully and nothing behind a wall', () => {
    const map = [
      '###########',
      '#.........#',
      '#.........#',
      '#....@....#',
      '#.........#',
      '#####.#####',
      '#.........#',
      '###########',
    ];
    const fov = new FieldOfView(10);
    fov.compute(5, 3, grid(map));
    for (let y = 1; y <= 4; y++) for (let x = 1; x <= 9; x++) expect(fov.isVisible(x, y)).toBe(true);
    expect(fov.isVisible(0, 0)).toBe(true); // walls themselves are visible
    expect(fov.isVisible(5, 6)).toBe(true); // straight through the door
    expect(fov.isVisible(1, 6)).toBe(false); // hidden behind the wall
    expect(fov.isVisible(9, 6)).toBe(false);
  });

  it('respects the radius', () => {
    const fov = new FieldOfView(3);
    fov.compute(0, 0, () => false);
    expect(fov.isVisible(3, 0)).toBe(true);
    expect(fov.isVisible(4, 0)).toBe(false);
    expect(fov.isVisible(3, 3)).toBe(false);
  });
});

describe('Procedural atlas', () => {
  it('registers every sprite referenced by a tile', () => {
    const atlas = buildAtlas(1);
    const reg = new TileRegistry();
    registerTiles(reg);
    for (const d of reg.defs) {
      expect(atlas.has(d.sprite)).toBe(true);
      if (d.face) expect(atlas.has(d.face)).toBe(true);
    }
    expect(atlas.used).toBeLessThan(atlas.capacity);
  });

  it('allocates frames in consecutive cells with correct UVs', () => {
    const a = new SpriteAtlas(64, 16);
    a.add('one', 1, (p) => p.fill(0xff0000));
    const i = a.add('anim', 3, (p, f) => p.set(f, 0, 0x00ff00));
    expect(i).toBe(1);
    expect(a.count('anim')).toBe(3);
    expect(Array.from(a.uvOf('anim', 2))).toEqual([0.75, 0, 1, 0.25]);
    // pixel (2,0) of frame 2 lives at x = 3*16 + 2 in the atlas
    expect(a.pixels[(3 * 16 + 2) * 4 + 1]).toBe(255);
  });
});
