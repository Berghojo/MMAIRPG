import { describe, expect, it } from 'vitest';
import { Rng, SimplexNoise, hash2, hashString, packColor } from '../src/engine';

describe('Rng', () => {
  it('is deterministic per seed', () => {
    const a = new Rng(42), b = new Rng(42), c = new Rng(43);
    const sa = Array.from({ length: 8 }, () => a.nextU32());
    const sb = Array.from({ length: 8 }, () => b.nextU32());
    const sc = Array.from({ length: 8 }, () => c.nextU32());
    expect(sa).toEqual(sb);
    expect(sa).not.toEqual(sc);
  });

  it('int() stays within inclusive bounds and covers them', () => {
    const r = new Rng(1);
    const seen = new Set<number>();
    for (let i = 0; i < 2000; i++) {
      const v = r.int(-2, 2);
      expect(v).toBeGreaterThanOrEqual(-2);
      expect(v).toBeLessThanOrEqual(2);
      seen.add(v);
    }
    expect(seen.size).toBe(5);
  });
});

describe('hashing', () => {
  it('hash2 differs for neighbouring and negative coordinates', () => {
    const vals = new Set([hash2(1, 0, 0), hash2(1, 1, 0), hash2(1, 0, 1), hash2(1, -1, 0), hash2(1, 0, -1), hash2(2, 0, 0)]);
    expect(vals.size).toBe(6);
  });
  it('hashString is stable', () => {
    expect(hashString('abc')).toBe(hashString('abc'));
    expect(hashString('abc')).not.toBe(hashString('abd'));
  });
  it('packColor uses r,g,b,a byte order', () => {
    const bytes = new Uint8Array(new Uint32Array([packColor(1, 2, 3, 4)]).buffer);
    expect([...bytes]).toEqual([1, 2, 3, 4]);
  });
});

describe('SimplexNoise', () => {
  it('is bounded, deterministic and continuous', () => {
    const n = new SimplexNoise(7);
    const m = new SimplexNoise(7);
    let min = 1, max = -1;
    for (let i = 0; i < 5000; i++) {
      const x = i * 0.173, y = i * 0.091 - 40;
      const v = n.noise2(x, y);
      expect(v).toBe(m.noise2(x, y));
      min = Math.min(min, v);
      max = Math.max(max, v);
      expect(Math.abs(n.noise2(x + 0.001, y) - v)).toBeLessThan(0.05);
    }
    expect(min).toBeGreaterThanOrEqual(-1);
    expect(max).toBeLessThanOrEqual(1);
    expect(max - min).toBeGreaterThan(1);
  });
  it('ridged() is in [0,1]', () => {
    const n = new SimplexNoise(3);
    for (let i = 0; i < 1000; i++) {
      const v = n.ridged(i * 0.37, i * 0.11);
      expect(v).toBeGreaterThanOrEqual(0);
      expect(v).toBeLessThanOrEqual(1);
    }
  });
});
