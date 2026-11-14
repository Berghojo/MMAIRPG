import { CHUNK_AREA, CHUNK_MASK, CHUNK_SHIFT, Chunk, chunkKey } from './chunk';
import type { TileRegistry } from './tiles';

export interface ChunkGenerator {
  /** Must be deterministic: same seed + coordinates => same tiles. */
  generate(chunk: Chunk): void;
}

export interface TileChange {
  x: number;
  y: number;
  tile: number;
}

/**
 * Endless chunked tile world.
 *
 * Chunks are generated on demand from the seed. Player modifications are stored as
 * sparse diffs and re-applied after (re)generation, so chunks can be unloaded at any
 * time - the same "seed + deltas" model an MMO server uses to sync clients cheaply.
 */
export class World {
  private readonly chunks = new Map<string, Chunk>();
  private readonly diffs = new Map<string, Map<number, number>>();
  private readonly exploredStore = new Map<string, Uint8Array>();
  private readonly listeners: ((c: TileChange) => void)[] = [];
  /** Remember explored tiles across unloads (client only). */
  trackExploration = true;

  constructor(
    readonly registry: TileRegistry,
    readonly generator: ChunkGenerator,
  ) {}

  get loadedChunks(): number {
    return this.chunks.size;
  }

  onTileChanged(fn: (c: TileChange) => void): void {
    this.listeners.push(fn);
  }

  peekChunk(cx: number, cy: number): Chunk | undefined {
    return this.chunks.get(chunkKey(cx, cy));
  }

  getChunk(cx: number, cy: number): Chunk {
    const key = chunkKey(cx, cy);
    let c = this.chunks.get(key);
    if (!c) {
      c = new Chunk(cx, cy);
      this.generator.generate(c);
      const diff = this.diffs.get(key);
      if (diff) for (const [i, t] of diff) c.tiles[i] = t;
      if (this.trackExploration) {
        let ex = this.exploredStore.get(key);
        if (!ex) {
          ex = new Uint8Array(CHUNK_AREA);
          this.exploredStore.set(key, ex);
        }
        c.explored = ex;
      }
      this.chunks.set(key, c);
    }
    return c;
  }

  getTile(x: number, y: number): number {
    return this.getChunk(x >> CHUNK_SHIFT, y >> CHUNK_SHIFT).tiles[((y & CHUNK_MASK) << CHUNK_SHIFT) | (x & CHUNK_MASK)];
  }

  /** Returns true if the tile actually changed. */
  setTile(x: number, y: number, tile: number): boolean {
    const cx = x >> CHUNK_SHIFT;
    const cy = y >> CHUNK_SHIFT;
    const c = this.getChunk(cx, cy);
    const lx = x & CHUNK_MASK;
    const ly = y & CHUNK_MASK;
    const i = (ly << CHUNK_SHIFT) | lx;
    if (c.tiles[i] === tile) return false;
    c.tiles[i] = tile;
    c.version++;
    const key = c.key;
    let diff = this.diffs.get(key);
    if (!diff) {
      diff = new Map();
      this.diffs.set(key, diff);
    }
    diff.set(i, tile);
    // Neighbouring chunk meshes depend on border tiles (wall faces, auto-ground).
    if (lx === 0) this.bump(cx - 1, cy);
    if (lx === CHUNK_MASK) this.bump(cx + 1, cy);
    if (ly === 0) this.bump(cx, cy - 1);
    if (ly === CHUNK_MASK) this.bump(cx, cy + 1);
    const change = { x, y, tile };
    for (const l of this.listeners) l(change);
    return true;
  }

  private bump(cx: number, cy: number): void {
    const c = this.peekChunk(cx, cy);
    if (c) c.version++;
  }

  isSolid(x: number, y: number): boolean {
    return this.registry.solidTable[this.getTile(x, y)] === 1;
  }

  isOpaque(x: number, y: number): boolean {
    return this.registry.opaqueTable[this.getTile(x, y)] === 1;
  }

  markExplored(x: number, y: number): void {
    this.getChunk(x >> CHUNK_SHIFT, y >> CHUNK_SHIFT).explored[((y & CHUNK_MASK) << CHUNK_SHIFT) | (x & CHUNK_MASK)] = 1;
  }

  isExplored(x: number, y: number): boolean {
    return this.getChunk(x >> CHUNK_SHIFT, y >> CHUNK_SHIFT).explored[((y & CHUNK_MASK) << CHUNK_SHIFT) | (x & CHUNK_MASK)] === 1;
  }

  /** All recorded modifications (what a server would persist / send on join). */
  allChanges(): TileChange[] {
    const out: TileChange[] = [];
    for (const [key, diff] of this.diffs) {
      const [cx, cy] = key.split(',').map(Number);
      for (const [i, tile] of diff) out.push({ x: (cx << CHUNK_SHIFT) + (i & CHUNK_MASK), y: (cy << CHUNK_SHIFT) + (i >> CHUNK_SHIFT), tile });
    }
    return out;
  }

  /** Drops chunks further than `radius` chunks away (Chebyshev distance). */
  unloadFar(centerCx: number, centerCy: number, radius: number): number {
    let n = 0;
    for (const [key, c] of this.chunks) {
      if (Math.abs(c.cx - centerCx) > radius || Math.abs(c.cy - centerCy) > radius) {
        this.chunks.delete(key);
        n++;
      }
    }
    return n;
  }
}
