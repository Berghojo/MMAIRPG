export const TILE_SIZE = 16;
export const CHUNK_SHIFT = 5;
export const CHUNK_SIZE = 1 << CHUNK_SHIFT; // 32x32 tiles
export const CHUNK_MASK = CHUNK_SIZE - 1;
export const CHUNK_AREA = CHUNK_SIZE * CHUNK_SIZE;

export const chunkKey = (cx: number, cy: number): string => `${cx},${cy}`;

export class Chunk {
  readonly tiles = new Uint8Array(CHUNK_AREA);
  /** 0..255 "indoor-ness" (cave roof). Blocks sky light in the renderer. */
  readonly roof = new Uint8Array(CHUNK_AREA);
  /** Client-side fog-of-war memory (1 = seen before). */
  explored: Uint8Array = new Uint8Array(CHUNK_AREA);
  /** Bumped on every change; renderers rebuild their cached meshes when it differs. */
  version = 0;

  constructor(
    readonly cx: number,
    readonly cy: number,
  ) {}

  get key(): string {
    return chunkKey(this.cx, this.cy);
  }

  /** World tile coords of the chunk's top-left tile. */
  get tileX(): number {
    return this.cx << CHUNK_SHIFT;
  }
  get tileY(): number {
    return this.cy << CHUNK_SHIFT;
  }

  static index(lx: number, ly: number): number {
    return (ly << CHUNK_SHIFT) | lx;
  }

  get(lx: number, ly: number): number {
    return this.tiles[(ly << CHUNK_SHIFT) | lx];
  }

  set(lx: number, ly: number, tile: number): void {
    this.tiles[(ly << CHUNK_SHIFT) | lx] = tile;
  }
}
