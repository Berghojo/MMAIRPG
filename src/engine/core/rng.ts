/**
 * Deterministic hashing and random numbers.
 * Every procedural decision in the world is derived from (worldSeed, coordinates),
 * so server and every client produce byte-identical chunks without sending them.
 */

/** 32-bit integer finalizer ("lowbias32", Chris Wellons). */
export function hashU32(x: number): number {
  x = x >>> 0;
  x ^= x >>> 16;
  x = Math.imul(x, 0x7feb352d);
  x ^= x >>> 15;
  x = Math.imul(x, 0x846ca68b);
  x ^= x >>> 16;
  return x >>> 0;
}

export function hashCombine(seed: number, value: number): number {
  return hashU32((seed ^ (hashU32(value | 0) + 0x9e3779b9 + (seed << 6) + (seed >>> 2))) >>> 0);
}

export function hash2(seed: number, x: number, y: number): number {
  return hashCombine(hashCombine(seed, x), y);
}

export function hash3(seed: number, x: number, y: number, z: number): number {
  return hashCombine(hash2(seed, x, y), z);
}

/** Hash -> float in [0, 1). */
export const hashToFloat = (h: number): number => (h >>> 0) / 4294967296;

/** FNV-1a string hash, used to turn textual seeds into numbers. */
export function hashString(s: string): number {
  let h = 0x811c9dc5;
  for (let i = 0; i < s.length; i++) {
    h ^= s.charCodeAt(i);
    h = Math.imul(h, 0x01000193);
  }
  return h >>> 0;
}

/** Small fast PRNG (sfc32). */
export class Rng {
  private a: number;
  private b: number;
  private c: number;
  private d: number;

  constructor(seed: number) {
    this.a = hashU32(seed ^ 0x9e3779b9);
    this.b = hashU32(seed ^ 0x243f6a88);
    this.c = hashU32(seed ^ 0xb7e15162);
    this.d = 1;
    for (let i = 0; i < 12; i++) this.nextU32();
  }

  nextU32(): number {
    const t = (((this.a + this.b) | 0) + this.d) | 0;
    this.d = (this.d + 1) | 0;
    this.a = this.b ^ (this.b >>> 9);
    this.b = (this.c + (this.c << 3)) | 0;
    this.c = (this.c << 21) | (this.c >>> 11);
    this.c = (this.c + t) | 0;
    return t >>> 0;
  }

  /** Float in [0, 1). */
  next(): number {
    return this.nextU32() / 4294967296;
  }

  range(min: number, max: number): number {
    return min + (max - min) * this.next();
  }

  /** Integer in [min, max] (inclusive). */
  int(min: number, max: number): number {
    return min + Math.floor(this.next() * (max - min + 1));
  }

  chance(p: number): boolean {
    return this.next() < p;
  }

  pick<T>(items: readonly T[]): T {
    return items[Math.floor(this.next() * items.length)];
  }
}
