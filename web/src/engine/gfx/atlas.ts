import { Rng, hashString } from '../core/rng';
import type { GL } from './gl';
import { Texture } from './texture';

export type UvRect = Float32Array; // [u0, v0, u1, v1]

/** Pixel painter for one atlas cell. Colours are 0xRRGGBB plus a separate alpha. */
export class Painter {
  constructor(
    private readonly px: Uint8Array,
    private readonly stride: number,
    private readonly ox: number,
    private readonly oy: number,
    readonly size: number,
  ) {}

  private idx(x: number, y: number): number {
    return ((this.oy + y) * this.stride + this.ox + x) * 4;
  }

  inside(x: number, y: number): boolean {
    return x >= 0 && y >= 0 && x < this.size && y < this.size;
  }

  set(x: number, y: number, hex: number, a = 255): void {
    x |= 0;
    y |= 0;
    if (!this.inside(x, y)) return;
    const i = this.idx(x, y);
    this.px[i] = (hex >> 16) & 255;
    this.px[i + 1] = (hex >> 8) & 255;
    this.px[i + 2] = hex & 255;
    this.px[i + 3] = a;
  }

  /** Returns 0xRRGGBB, or -1 for transparent pixels. */
  get(x: number, y: number): number {
    if (!this.inside(x, y)) return -1;
    const i = this.idx(x, y);
    if (this.px[i + 3] === 0) return -1;
    return (this.px[i] << 16) | (this.px[i + 1] << 8) | this.px[i + 2];
  }

  alpha(x: number, y: number): number {
    return this.inside(x, y) ? this.px[this.idx(x, y) + 3] : 0;
  }

  fill(hex: number, a = 255): void {
    this.rect(0, 0, this.size, this.size, hex, a);
  }

  rect(x: number, y: number, w: number, h: number, hex: number, a = 255): void {
    for (let j = y; j < y + h; j++) for (let i = x; i < x + w; i++) this.set(i, j, hex, a);
  }

  circle(cx: number, cy: number, r: number, hex: number, a = 255): void {
    for (let y = Math.floor(cy - r); y <= Math.ceil(cy + r); y++)
      for (let x = Math.floor(cx - r); x <= Math.ceil(cx + r); x++) {
        const dx = x + 0.5 - cx, dy = y + 0.5 - cy;
        if (dx * dx + dy * dy <= r * r) this.set(x, y, hex, a);
      }
  }

  ellipse(cx: number, cy: number, rx: number, ry: number, hex: number, a = 255): void {
    for (let y = Math.floor(cy - ry); y <= Math.ceil(cy + ry); y++)
      for (let x = Math.floor(cx - rx); x <= Math.ceil(cx + rx); x++) {
        const dx = (x + 0.5 - cx) / rx, dy = (y + 0.5 - cy) / ry;
        if (dx * dx + dy * dy <= 1) this.set(x, y, hex, a);
      }
  }

  line(x0: number, y0: number, x1: number, y1: number, hex: number, a = 255): void {
    const steps = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), 1);
    for (let s = 0; s <= steps; s++) {
      const t = s / steps;
      this.set(Math.round(x0 + (x1 - x0) * t), Math.round(y0 + (y1 - y0) * t), hex, a);
    }
  }

  /** Applies fn to every opaque pixel. */
  map(fn: (x: number, y: number, c: number) => number): void {
    for (let y = 0; y < this.size; y++)
      for (let x = 0; x < this.size; x++) {
        const c = this.get(x, y);
        if (c >= 0) this.set(x, y, fn(x, y, c), this.alpha(x, y));
      }
  }

  /** Draws a 1px outline around all opaque pixels. */
  outline(hex: number): void {
    const s = this.size;
    const solid = new Uint8Array(s * s);
    for (let y = 0; y < s; y++) for (let x = 0; x < s; x++) solid[y * s + x] = this.alpha(x, y) > 0 ? 1 : 0;
    const at = (x: number, y: number) => (x >= 0 && y >= 0 && x < s && y < s ? solid[y * s + x] : 0);
    for (let y = 0; y < s; y++)
      for (let x = 0; x < s; x++)
        if (!solid[y * s + x] && (at(x - 1, y) || at(x + 1, y) || at(x, y - 1) || at(x, y + 1))) this.set(x, y, hex);
  }
}

export type PaintFn = (p: Painter, frame: number, rng: Rng) => void;

interface SpriteEntry {
  index: number;
  count: number;
}

/**
 * Procedural texture atlas: every sprite is painted by code at startup (no image assets).
 * Sprites with several frames occupy consecutive cells, so a shader can animate with `index + frame`.
 */
export class SpriteAtlas {
  readonly pixels: Uint8Array;
  readonly cols: number;
  private next = 0;
  private readonly entries = new Map<string, SpriteEntry>();
  private readonly uvCache: UvRect[] = [];

  constructor(
    readonly size = 512,
    readonly cell = 16,
    private readonly seed = 1,
  ) {
    this.pixels = new Uint8Array(size * size * 4);
    this.cols = size / cell;
  }

  get capacity(): number {
    return this.cols * this.cols;
  }

  get used(): number {
    return this.next;
  }

  /** Registers `count` consecutive cells (animation frames or variants). */
  add(name: string, count: number, paint: PaintFn): number {
    if (this.entries.has(name)) throw new Error(`Sprite "${name}" existiert bereits`);
    if (this.next + count > this.capacity) throw new Error('Sprite-Atlas ist voll');
    const index = this.next;
    for (let f = 0; f < count; f++) {
      const cellIndex = index + f;
      const ox = (cellIndex % this.cols) * this.cell;
      const oy = Math.floor(cellIndex / this.cols) * this.cell;
      const rng = new Rng(hashString(name) ^ (this.seed * 7919) ^ (f * 104729));
      paint(new Painter(this.pixels, this.size, ox, oy, this.cell), f, rng);
    }
    this.entries.set(name, { index, count });
    this.next += count;
    return index;
  }

  has(name: string): boolean {
    return this.entries.has(name);
  }

  index(name: string): number {
    const e = this.entries.get(name);
    if (!e) throw new Error(`Unbekannter Sprite "${name}"`);
    return e.index;
  }

  count(name: string): number {
    return this.entries.get(name)?.count ?? 0;
  }

  /** UV rectangle of a cell (cached). */
  uv(index: number): UvRect {
    let r = this.uvCache[index];
    if (!r) {
      const x = (index % this.cols) * this.cell;
      const y = Math.floor(index / this.cols) * this.cell;
      r = new Float32Array([x / this.size, y / this.size, (x + this.cell) / this.size, (y + this.cell) / this.size]);
      this.uvCache[index] = r;
    }
    return r;
  }

  uvOf(name: string, frame = 0): UvRect {
    const e = this.entries.get(name);
    if (!e) throw new Error(`Unbekannter Sprite "${name}"`);
    return this.uv(e.index + (frame % e.count));
  }

  createTexture(gl: GL): Texture {
    return new Texture(gl, this.size, this.size, { filter: 'nearest', wrap: 'clamp' }, this.pixels);
  }
}
