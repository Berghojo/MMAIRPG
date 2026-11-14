import { CHUNK_SIZE, Chunk, Rng, SimplexNoise, hash2, hashToFloat, smoothstep, type ChunkGenerator, type World } from '../../engine';
import type { TileIds } from './tiles';

/** Biome thresholds on the elevation field. */
const DEEP = -0.34;
const SHALLOW = -0.2;
const BEACH = -0.14;
const MOUNTAIN = 0.36;

/**
 * Deterministic overworld: oceans, beaches, meadows, forests and mountains riddled with
 * caves (ridged-noise tunnels + noise caverns), plus ruins placed per chunk.
 * Pure function of (seed, chunk coords) - identical on server and all clients.
 */
export class OverworldGenerator implements ChunkGenerator {
  private readonly elevation: SimplexNoise;
  private readonly moisture: SimplexNoise;
  private readonly caves: SimplexNoise;
  private readonly caverns: SimplexNoise;
  private readonly detail: SimplexNoise;

  constructor(
    readonly seed: number,
    private readonly T: TileIds,
  ) {
    this.elevation = new SimplexNoise(seed);
    this.moisture = new SimplexNoise(seed ^ 0x5bd1e995);
    this.caves = new SimplexNoise(seed ^ 0x27d4eb2f);
    this.caverns = new SimplexNoise(seed ^ 0x165667b1);
    this.detail = new SimplexNoise(seed ^ 0x9e3779b9);
  }

  elevationAt(x: number, y: number): number {
    return this.elevation.fbm(x / 230, y / 230, 5) * 1.1 + this.detail.noise2(x / 21, y / 21) * 0.07;
  }

  private baseTile(x: number, y: number): { tile: number; roof: number } {
    const T = this.T;
    const e = this.elevationAt(x, y);
    const h = hashToFloat(hash2(this.seed, x, y));

    if (e < DEEP) return { tile: T.DEEP_WATER, roof: 0 };
    if (e < SHALLOW) return { tile: T.WATER, roof: 0 };
    if (e < BEACH) return { tile: T.SAND, roof: 0 };

    if (e > MOUNTAIN) {
      const roof = Math.round(smoothstep(MOUNTAIN + 0.01, MOUNTAIN + 0.07, e) * 255);
      const tunnel = this.caves.ridged(x / 52, y / 52, 3);
      const cavern = this.caverns.fbm(x / 34, y / 34, 3);
      const open = tunnel > 0.83 || cavern > 0.42 - (e - MOUNTAIN) * 0.15;
      if (!open) return { tile: T.ROCK_WALL, roof };
      if (e > 0.52 && this.detail.fbm(x / 14, y / 14, 2) > 0.38) return { tile: T.LAVA, roof };
      if (h < 0.012) return { tile: T.CRYSTAL, roof };
      if (h < 0.022) return { tile: T.BONES, roof };
      return { tile: T.ROCK_FLOOR, roof };
    }

    const m = this.moisture.fbm(x / 170, y / 170, 4);
    if (m > 0.18) {
      // forest, denser with moisture; pines up on the hills
      const density = smoothstep(0.18, 0.55, m) * 0.55 + 0.05;
      if (h < density) return { tile: e > 0.2 ? T.PINE : T.TREE, roof: 0 };
      return { tile: h < density + 0.12 ? T.TALL_GRASS : T.GRASS, roof: 0 };
    }
    if (m < -0.32) return { tile: h < 0.04 ? T.GRASS : T.DIRT, roof: 0 };
    if (h < 0.09) return { tile: T.TALL_GRASS, roof: 0 };
    if (h < 0.115) return { tile: T.FLOWERS, roof: 0 };
    if (h < 0.125) return { tile: T.TREE, roof: 0 };
    return { tile: T.GRASS, roof: 0 };
  }

  generate(chunk: Chunk): void {
    const ox = chunk.tileX;
    const oy = chunk.tileY;
    for (let ly = 0; ly < CHUNK_SIZE; ly++)
      for (let lx = 0; lx < CHUNK_SIZE; lx++) {
        const { tile, roof } = this.baseTile(ox + lx, oy + ly);
        const i = Chunk.index(lx, ly);
        chunk.tiles[i] = tile;
        chunk.roof[i] = roof;
      }
    const rng = new Rng(hash2(this.seed ^ 0xbeef, chunk.cx, chunk.cy));
    if (rng.chance(0.16)) this.placeRuin(chunk, rng);
  }

  /** A crumbling stone building, entirely inside this chunk (no cross-chunk dependencies). */
  private placeRuin(chunk: Chunk, rng: Rng): void {
    const T = this.T;
    const w = rng.int(7, 14);
    const h = rng.int(6, 11);
    const x0 = rng.int(1, CHUNK_SIZE - w - 1);
    const y0 = rng.int(1, CHUNK_SIZE - h - 1);
    const land = new Set([T.GRASS, T.TALL_GRASS, T.FLOWERS, T.DIRT, T.TREE, T.PINE, T.SAND]);
    for (let y = y0 - 1; y <= y0 + h; y++) for (let x = x0 - 1; x <= x0 + w; x++) if (!land.has(chunk.get(x, y))) return;

    const doorX = x0 + rng.int(2, w - 3);
    for (let y = y0; y < y0 + h; y++)
      for (let x = x0; x < x0 + w; x++) {
        const edge = x === x0 || y === y0 || x === x0 + w - 1 || y === y0 + h - 1;
        if (edge) {
          const door = y === y0 + h - 1 && (x === doorX || x === doorX + 1);
          const decayed = rng.chance(0.13) && x !== x0 && x !== x0 + w - 1;
          chunk.set(x, y, door || decayed ? T.STONE_FLOOR : T.STONE_WALL);
        } else {
          chunk.set(x, y, rng.chance(0.12) ? T.TALL_GRASS : rng.chance(0.03) ? T.BONES : T.STONE_FLOOR);
        }
      }
    // torches on the north wall (their front face is visible from inside)
    for (const tx of [x0 + 2, x0 + w - 3]) if (chunk.get(tx, y0) === T.STONE_WALL) chunk.set(tx, y0, T.WALL_TORCH);
    // pillars in larger rooms
    if (w >= 10 && h >= 8) {
      chunk.set(x0 + 3, y0 + 3, T.STONE_WALL);
      chunk.set(x0 + w - 4, y0 + 3, T.STONE_WALL);
    }
  }
}

/** Finds a walkable spawn point near (x, y) with some open space around it. */
export function findSpawn(world: World, x = 0, y = 0): { x: number; y: number } {
  const ok = (px: number, py: number) => {
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) if (world.isSolid(px + dx, py + dy)) return false;
    return world.getChunk(px >> 5, py >> 5).roof[((py & 31) << 5) | (px & 31)] === 0;
  };
  for (let r = 0; r < 400; r++)
    for (let dy = -r; dy <= r; dy++)
      for (let dx = -r; dx <= r; dx++) {
        if (Math.max(Math.abs(dx), Math.abs(dy)) !== r) continue;
        if (ok(x + dx, y + dy)) return { x: x + dx, y: y + dy };
      }
  return { x, y };
}
