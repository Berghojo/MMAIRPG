import { packColor } from '../core/math';
import type { UvRect } from './atlas';
import type { SpriteBatch } from './spriteBatch';
import type { Texture } from './texture';

export interface ParticleSpec {
  x: number;
  y: number;
  vx?: number;
  vy?: number;
  life?: number;
  size?: number;
  /** End size multiplier. */
  grow?: number;
  gravity?: number;
  drag?: number;
  r?: number;
  g?: number;
  b?: number;
  additive?: boolean;
}

interface Particle {
  x: number;
  y: number;
  vx: number;
  vy: number;
  age: number;
  life: number;
  size: number;
  grow: number;
  gravity: number;
  drag: number;
  r: number;
  g: number;
  b: number;
  additive: boolean;
}

/** CPU particle system rendered through the sprite batch (pooled, allocation free). */
export class ParticleSystem {
  private readonly pool: Particle[] = [];
  private readonly live: Particle[] = [];

  constructor(readonly max = 4000) {}

  get count(): number {
    return this.live.length;
  }

  emit(s: ParticleSpec): void {
    if (this.live.length >= this.max) return;
    const p = this.pool.pop() ?? ({} as Particle);
    p.x = s.x;
    p.y = s.y;
    p.vx = s.vx ?? 0;
    p.vy = s.vy ?? 0;
    p.age = 0;
    p.life = s.life ?? 1;
    p.size = s.size ?? 2;
    p.grow = s.grow ?? 1;
    p.gravity = s.gravity ?? 0;
    p.drag = s.drag ?? 0;
    p.r = s.r ?? 255;
    p.g = s.g ?? 255;
    p.b = s.b ?? 255;
    p.additive = s.additive ?? false;
    this.live.push(p);
  }

  update(dt: number): void {
    const l = this.live;
    for (let i = l.length - 1; i >= 0; i--) {
      const p = l[i];
      p.age += dt;
      if (p.age >= p.life) {
        l[i] = l[l.length - 1];
        l.pop();
        this.pool.push(p);
        continue;
      }
      const d = Math.exp(-p.drag * dt);
      p.vx *= d;
      p.vy = p.vy * d + p.gravity * dt;
      p.x += p.vx * dt;
      p.y += p.vy * dt;
    }
  }

  draw(batch: SpriteBatch, tex: Texture, uv: UvRect): void {
    for (const additive of [false, true]) {
      batch.setBlend(additive ? 'additive' : 'alpha');
      for (const p of this.live) {
        if (p.additive !== additive) continue;
        const t = p.age / p.life;
        const size = p.size * (1 + (p.grow - 1) * t);
        const a = Math.round(255 * (1 - t * t));
        batch.draw(tex, p.x, p.y, size, size, uv, packColor(p.r, p.g, p.b, a));
      }
    }
    batch.setBlend('alpha');
  }
}
