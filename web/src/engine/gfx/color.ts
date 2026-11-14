/** Helpers for 0xRRGGBB colours used by the procedural sprite painters. */
const c8 = (v: number): number => (v < 0 ? 0 : v > 255 ? 255 : Math.round(v));

export function rgb(r: number, g: number, b: number): number {
  return (c8(r) << 16) | (c8(g) << 8) | c8(b);
}

export function shade(hex: number, f: number): number {
  return rgb(((hex >> 16) & 255) * f, ((hex >> 8) & 255) * f, (hex & 255) * f);
}

export function mixHex(a: number, b: number, t: number): number {
  const ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
  const br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;
  return rgb(ar + (br - ar) * t, ag + (bg - ag) * t, ab + (bb - ab) * t);
}

/** HSL (h in [0,1)) -> 0xRRGGBB. */
export function hsl(h: number, s: number, l: number): number {
  const k = (n: number) => (n + h * 12) % 12;
  const a = s * Math.min(l, 1 - l);
  const f = (n: number) => l - a * Math.max(-1, Math.min(k(n) - 3, Math.min(9 - k(n), 1)));
  return rgb(f(0) * 255, f(8) * 255, f(4) * 255);
}
