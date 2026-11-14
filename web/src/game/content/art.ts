import { Rng, SpriteAtlas, hash2, hashToFloat, hsl, mixHex, shade, type Painter } from '../../engine';

/**
 * All graphics are generated procedurally at startup - no image files.
 * Each painter draws one 16x16 cell; multi-cell sprites are variants or animation frames.
 */
const TAU = Math.PI * 2;
const pn = (x: number, y: number, seed: number) => hashToFloat(hash2(seed, x, y));

function noisy(p: Painter, base: number, amount: number, rng: Rng): void {
  for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) p.set(x, y, shade(base, 1 + (rng.next() - 0.5) * amount));
}

function flame(p: Painter, cx: number, top: number, frame: number): void {
  const sway = frame === 0 ? 0 : 1;
  const outer = 0xf0761c;
  const mid = 0xffb238;
  const core = 0xfff0a8;
  p.rect(cx - 1, top + 2, 4, 3, outer);
  p.rect(cx, top + 1, 2, 1, outer);
  p.set(cx + sway, top, outer);
  p.rect(cx, top + 2, 2, 3, mid);
  p.set(cx + sway, top + 1, mid);
  p.rect(cx, top + 3, 2, 2, core);
  p.set(cx - 1 + sway * 3, top + 1, 0xc84010);
}

interface Palette {
  skin: number;
  hair: number;
  tunic: number;
  tunicDark: number;
  belt: number;
  pants: number;
  boots: number;
  weapon?: 'sword' | 'staff' | 'axe';
  eyes?: number;
}

function humanoid(p: Painter, pal: Palette, frame: number): void {
  const eyes = pal.eyes ?? 0x1c1a24;
  // head
  p.rect(6, 1, 4, 1, pal.hair);
  p.rect(5, 2, 6, 2, pal.hair);
  p.rect(5, 4, 6, 3, pal.skin);
  p.set(5, 4, pal.hair);
  p.set(10, 4, pal.hair);
  p.set(6, 5, eyes);
  p.set(9, 5, eyes);
  p.rect(6, 6, 4, 1, shade(pal.skin, 0.88));
  // torso
  p.rect(5, 7, 6, 4, pal.tunic);
  p.rect(9, 7, 2, 4, pal.tunicDark);
  p.rect(5, 10, 6, 1, pal.belt);
  p.set(7, 10, 0xd8b04a);
  // arms (swing while walking)
  const a = frame === 1 ? 1 : 0;
  p.rect(4, 7 + a, 1, 3, pal.tunicDark);
  p.set(4, 10 + a, pal.skin);
  p.rect(11, 8 - a, 1, 3, pal.tunicDark);
  p.set(11, 11 - a, pal.skin);
  // legs
  if (frame === 0) {
    p.rect(6, 11, 2, 3, pal.pants);
    p.rect(8, 11, 2, 3, shade(pal.pants, 0.85));
    p.rect(6, 14, 2, 1, pal.boots);
    p.rect(8, 14, 2, 1, pal.boots);
  } else {
    p.rect(5, 11, 2, 2, pal.pants);
    p.rect(5, 13, 2, 1, pal.boots);
    p.rect(9, 11, 2, 3, shade(pal.pants, 0.85));
    p.rect(9, 14, 2, 1, pal.boots);
  }
  // weapon in the right hand
  const hy = 11 - a;
  if (pal.weapon === 'sword') {
    p.line(12, hy - 6, 12, hy - 1, 0xd0d4e0);
    p.set(12, hy - 6, 0xffffff);
    p.rect(11, hy - 1, 3, 1, 0x8a6a2a);
    p.set(12, hy, 0x5a3a1c);
  } else if (pal.weapon === 'staff') {
    p.line(12, hy - 8, 12, hy + 3, 0x7a5228);
    p.rect(11, hy - 9, 3, 2, 0x8ae0ff);
  } else if (pal.weapon === 'axe') {
    p.line(12, hy - 6, 12, hy + 1, 0x7a5228);
    p.rect(13, hy - 6, 2, 3, 0xb8bcc8);
  }
  p.outline(0x16121a);
}

export const ADVENTURER_VARIANTS = 8;

export function buildAtlas(seed: number): SpriteAtlas {
  const atlas = new SpriteAtlas(512, 16, seed);

  // ---------------------------------------------------------------- terrain
  atlas.add('void', 1, (p) => p.fill(0x000000));

  atlas.add('grass', 4, (p, _f, rng) => {
    noisy(p, 0x4f8f3c, 0.16, rng);
    for (let i = 0; i < 9; i++) {
      const x = rng.int(0, 15), y = rng.int(1, 15);
      p.set(x, y, 0x6fae4e);
      p.set(x, y - 1, 0x62a046);
    }
    for (let i = 0; i < 6; i++) p.set(rng.int(0, 15), rng.int(0, 15), 0x3d7330);
  });

  atlas.add('tallgrass', 2, (p, _f, rng) => {
    for (let i = 0; i < 7; i++) {
      const x = rng.int(1, 14), h = rng.int(4, 8), lean = rng.pick([-1, 0, 1]);
      const col = rng.pick([0x5fa043, 0x6db84c, 0x4a8a36]);
      const base = rng.int(12, 15);
      for (let k = 0; k < h; k++) p.set(x + Math.round((lean * k * 1.5) / h), base - k, k >= h - 2 ? shade(col, 1.2) : col);
    }
  });

  atlas.add('flowers', 3, (p, _f, rng) => {
    const petals = [0xe04848, 0xf4f4f4, 0xb060e0, 0x4f8ff0, 0xf0d040];
    const n = rng.int(2, 4);
    for (let i = 0; i < n; i++) {
      const x = rng.int(2, 13), y = rng.int(3, 11);
      const c = rng.pick(petals);
      p.line(x, y + 1, x, y + 3, 0x3d7330);
      p.set(x - 1, y, c);
      p.set(x + 1, y, c);
      p.set(x, y - 1, c);
      p.set(x, y + 1, c);
      p.set(x, y, 0xffe070);
    }
  });

  atlas.add('dirt', 3, (p, _f, rng) => {
    noisy(p, 0x80603e, 0.18, rng);
    for (let i = 0; i < 5; i++) p.set(rng.int(0, 15), rng.int(0, 15), 0x5e4630);
    for (let i = 0; i < 3; i++) {
      const x = rng.int(0, 14), y = rng.int(0, 15);
      p.rect(x, y, 2, 1, 0x9a7a54);
    }
  });

  atlas.add('sand', 3, (p, _f, rng) => {
    noisy(p, 0xd9c58c, 0.08, rng);
    for (let i = 0; i < 8; i++) p.set(rng.int(0, 15), rng.int(0, 15), rng.chance(0.5) ? 0xc4ae74 : 0xeadaa4);
  });

  const waterPainter = (base: number, hi: number, mid: number, low: number, thr: number) => (p: Painter, f: number) => {
    for (let y = 0; y < 16; y++)
      for (let x = 0; x < 16; x++) {
        const v =
          Math.sin(((x + y * 0.5) / 16) * TAU * 2 + (f * TAU) / 4) +
          0.6 * Math.sin(((x * 0.5 - y) / 16) * TAU * 2 + (f * TAU) / 2);
        let c = base;
        if (v > thr) c = hi;
        else if (v > thr - 0.55) c = mid;
        else if (v < -1.1) c = low;
        p.set(x, y, shade(c, 0.96 + pn(x, y, 3) * 0.08));
      }
  };
  atlas.add('water', 4, waterPainter(0x2e6db4, 0x86c0ee, 0x4a88cc, 0x255d9e, 1.2));
  atlas.add('deepwater', 4, waterPainter(0x1d4785, 0x3f72b4, 0x23528f, 0x163a6e, 1.35));

  atlas.add('lava', 4, (p, f) => {
    for (let y = 0; y < 16; y++)
      for (let x = 0; x < 16; x++) {
        const v =
          Math.sin(((x + y) / 16) * TAU + (f * TAU) / 4) +
          Math.sin(((x - y * 0.5) / 16) * TAU * 2 - (f * TAU) / 4) +
          (pn(x, y, 9) - 0.5) * 0.8;
        const c = v > 1.25 ? 0xffe070 : v > 0.55 ? 0xff8a2a : v < -1.0 ? 0x7a2010 : 0xc03c16;
        p.set(x, y, c);
      }
  });

  atlas.add('rockfloor', 3, (p, _f, rng) => {
    noisy(p, 0x5d5751, 0.14, rng);
    let x = rng.int(2, 13), y = rng.int(2, 13);
    for (let i = 0; i < 7; i++) {
      p.set(x, y, 0x45403b);
      x += rng.int(-1, 1);
      y += rng.int(0, 1);
    }
    for (let i = 0; i < 4; i++) p.set(rng.int(0, 15), rng.int(0, 15), 0x726b64);
  });

  atlas.add('rockwall_top', 1, (p, _f, rng) => {
    noisy(p, 0x34302c, 0.2, rng);
    for (let i = 0; i < 6; i++) p.set(rng.int(0, 15), rng.int(0, 15), 0x443e39);
  });

  atlas.add('rockwall_face', 1, (p, _f, rng) => {
    for (let y = 0; y < 16; y++)
      for (let x = 0; x < 16; x++) {
        const base = y < 2 ? 0x7a736c : y > 12 ? 0x3e3834 : mixHex(0x625a52, 0x4a433d, y / 13);
        p.set(x, y, shade(base, 1 + (rng.next() - 0.5) * 0.16));
      }
    for (let i = 0; i < 3; i++) {
      let x = rng.int(1, 14);
      const end = rng.int(8, 13);
      for (let y = 3; y < end; y++) {
        p.set(x, y, 0x3a342f);
        if (rng.chance(0.3)) x += rng.pick([-1, 1]);
      }
    }
  });

  atlas.add('stonefloor', 3, (p, f, rng) => {
    const slab = [0, 1, 2, 3].map(() => rng.range(0.9, 1.06));
    for (let y = 0; y < 16; y++)
      for (let x = 0; x < 16; x++) {
        const off = y >= 8 ? 4 : 0;
        const mortar = y % 8 === 0 || (x + off) % 8 === 0;
        const si = (y >= 8 ? 2 : 0) + (((x + off) >> 3) & 1);
        const c = mortar ? 0x67625a : shade(0x8c8579, slab[si] * (1 + (rng.next() - 0.5) * 0.08));
        p.set(x, y, c);
      }
    if (f === 1) {
      let x = rng.int(3, 12), y = rng.int(2, 6);
      for (let i = 0; i < 6; i++) {
        p.set(x, y, 0x5e5850);
        x += rng.int(-1, 1);
        y += 1;
      }
    }
    if (f === 2) for (let i = 0; i < 9; i++) p.set(rng.int(0, 6), rng.int(9, 15), rng.pick([0x5d7a3e, 0x4e6a34]));
  });

  atlas.add('stonewall_top', 1, (p, _f, rng) => {
    noisy(p, 0x46424c, 0.12, rng);
    for (let i = 0; i < 5; i++) p.set(rng.int(1, 14), rng.int(1, 14), 0x524e58);
  });

  const bricks = (p: Painter, rng: Rng) => {
    for (let y = 0; y < 16; y++)
      for (let x = 0; x < 16; x++) {
        let c: number;
        if (y < 2) c = shade(0xaaa4ae, 1 + (rng.next() - 0.5) * 0.08);
        else {
          const row = (y - 2) >> 2;
          const off = row & 1 ? 4 : 0;
          if ((y - 2) % 4 === 3 || (x + off) % 8 === 7) c = 0x55515a;
          else {
            const h = pn(row, (x + off) >> 3, 77);
            c = shade(0x8b8590, (0.86 + h * 0.2) * (1 + (rng.next() - 0.5) * 0.06));
          }
        }
        if (y === 15) c = shade(c, 0.72);
        p.set(x, y, c);
      }
  };
  atlas.add('stonewall_face', 1, (p, _f, rng) => bricks(p, rng));
  atlas.add('stonewall_torch', 2, (p, f) => {
    bricks(p, new Rng(4242)); // same bricks in both frames
    p.rect(7, 10, 2, 3, 0x2b2725);
    p.rect(6, 9, 4, 1, 0x3a3532);
    flame(p, 7, 4, f);
  });

  atlas.add('torch', 2, (p, f) => {
    p.rect(7, 8, 2, 7, 0x6a4526);
    p.rect(8, 8, 1, 7, 0x50331c);
    p.rect(6, 14, 4, 2, 0x3a3532);
    p.rect(6, 7, 4, 2, 0x3a3532);
    flame(p, 7, 2, f);
    p.outline(0x1a1410);
  });

  atlas.add('tree', 2, (p, f) => {
    const base = f === 0 ? 0x3a8a3a : 0x4f8a2c;
    const hi = shade(base, 1.3);
    const dark = shade(base, 0.68);
    p.rect(7, 11, 2, 5, 0x6a4526);
    p.rect(8, 11, 1, 5, 0x4e321b);
    p.set(6, 15, 0x5a3a20);
    p.set(9, 15, 0x5a3a20);
    for (let y = 0; y < 14; y++)
      for (let x = 0; x < 16; x++) {
        const dx = x + 0.5 - 8, dy = y + 0.5 - 6.5;
        const d = Math.sqrt(dx * dx + dy * dy) + (pn(x, y, 11 + f) - 0.5) * 1.8;
        if (d > 6.4) continue;
        const l = (-dx - dy) / 9 + (pn(x, y, 5 + f) - 0.5) * 0.4;
        p.set(x, y, l > 0.35 ? hi : l < -0.3 ? dark : base);
      }
    p.outline(0x1b3f1f);
  });

  atlas.add('pine', 2, (p, f) => {
    const base = f === 0 ? 0x2d6a45 : 0x356e3a;
    p.rect(7, 12, 2, 4, 0x5a3a20);
    for (let y = 1; y < 13; y++) {
      const tier = Math.floor((y - 1) / 4);
      const w = 0.6 + ((y - 1) % 4) * 0.9 + tier * 1.1;
      for (let x = 0; x < 16; x++) {
        const dx = x + 0.5 - 8;
        if (Math.abs(dx) > w) continue;
        const c = dx < -w * 0.3 ? shade(base, 1.25) : dx > w * 0.4 ? shade(base, 0.72) : base;
        p.set(x, y, c);
      }
    }
    p.outline(0x163525);
  });

  atlas.add('crystal', 2, (p, f, rng) => {
    const shards = [
      { x: 4, w: 2, h: 7 },
      { x: 7, w: 3, h: 11 },
      { x: 11, w: 2, h: 6 },
    ];
    for (const s of shards)
      for (let k = 0; k < s.h; k++) {
        const ww = k >= s.h - 2 ? 1 : s.w;
        for (let i = 0; i < ww; i++) p.set(s.x + i + (ww === 1 ? Math.floor(s.w / 2) : 0), 14 - k, i === 0 ? 0xc4f6ff : i === ww - 1 ? 0x2a90c0 : 0x5ad8ff);
      }
    if (f === 1) for (let i = 0; i < 3; i++) p.set(rng.int(4, 12), rng.int(4, 12), 0xffffff);
    p.outline(0x103a52);
  });

  atlas.add('bones', 1, (p) => {
    p.rect(4, 9, 4, 3, 0xe0d8c8);
    p.rect(5, 12, 2, 1, 0xc8c0b0);
    p.set(5, 10, 0x302a26);
    p.set(7, 10, 0x302a26);
    p.line(9, 13, 13, 11, 0xd8d0c0);
    p.set(9, 12, 0xe8e0d0);
    p.set(13, 10, 0xe8e0d0);
  });

  // --------------------------------------------------------------- entities
  const hero: Palette = {
    skin: 0xf0c8a0, hair: 0x6a3a1c, tunic: 0x2f62c8, tunicDark: 0x244c9c,
    belt: 0x5a3a1c, pants: 0x3a3a48, boots: 0x2a2020, weapon: 'sword',
  };
  atlas.add('hero', 2, (p, f) => humanoid(p, hero, f));

  const skins = [0xf0c8a0, 0xd8a47c, 0xa8724c, 0x7a5034];
  const hairs = [0x2a1a10, 0x6a3a1c, 0xd8b048, 0xa83a1a, 0xe8e8e8, 0x3a2a4a];
  const weapons: Palette['weapon'][] = ['sword', 'staff', 'axe'];
  for (let i = 0; i < ADVENTURER_VARIANTS; i++) {
    let pal: Palette | null = null;
    atlas.add(`adventurer${i}`, 2, (p, f, rng) => {
      if (!pal) {
        const tunic = hsl((i / ADVENTURER_VARIANTS + rng.next() * 0.05) % 1, 0.55, 0.45);
        pal = {
          skin: rng.pick(skins), hair: rng.pick(hairs), tunic, tunicDark: shade(tunic, 0.75),
          belt: 0x4a3018, pants: shade(hsl(rng.next(), 0.2, 0.3), 1), boots: 0x2a2020, weapon: rng.pick(weapons),
        };
      }
      humanoid(p, pal, f);
    });
  }

  atlas.add('skeleton', 2, (p, f) => {
    humanoid(p, {
      skin: 0xe8e4d8, hair: 0xe8e4d8, tunic: 0xd8d4c8, tunicDark: 0xb8b4a8, belt: 0x8a8478,
      pants: 0xc8c4b8, boots: 0xa8a498, weapon: 'axe', eyes: 0xff3a2a,
    }, f);
    p.line(6, 8, 9, 8, 0x8a8478);
    p.line(6, 9, 9, 9, 0x8a8478);
  });

  // greyscale so it can be tinted per monster
  atlas.add('slime', 2, (p, f) => {
    const ry = f === 0 ? 4.2 : 3.4;
    const rx = f === 0 ? 5.6 : 6.4;
    const cy = 15 - ry;
    p.ellipse(8, cy, rx, ry, 0xe6e6e6);
    for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) if (p.alpha(x, y) && y > cy + 1) p.set(x, y, 0xb4b4b4);
    p.set(5, Math.round(cy - 2), 0xffffff);
    p.set(6, Math.round(cy - 2), 0xffffff);
    p.set(6, Math.round(cy), 0x1a1a1a);
    p.set(10, Math.round(cy), 0x1a1a1a);
    p.outline(0x2a2a2a);
  });

  atlas.add('bat', 2, (p, f) => {
    const body = 0x4a3a5a, wing = 0x5e4a72;
    if (f === 0) {
      for (let i = 0; i < 6; i++) {
        p.line(7 - i, 7 - Math.floor(i / 2), 7 - i, 8, wing);
        p.line(9 + i, 7 - Math.floor(i / 2), 9 + i, 8, wing);
      }
    } else {
      for (let i = 0; i < 6; i++) {
        p.line(7 - i, 8, 7 - i, 9 + Math.floor(i / 2), wing);
        p.line(9 + i, 8, 9 + i, 9 + Math.floor(i / 2), wing);
      }
    }
    p.circle(8, 8.5, 2.3, body);
    p.set(7, 5, body);
    p.set(9, 5, body);
    p.set(7, 8, 0xff4a4a);
    p.set(9, 8, 0xff4a4a);
    p.outline(0x140e1a);
  });

  // -------------------------------------------------------------------- fx/ui
  atlas.add('shadow', 1, (p) => p.ellipse(8, 14, 5.5, 1.8, 0x000000, 110));
  atlas.add('spark', 1, (p) => {
    for (let y = 0; y < 16; y++)
      for (let x = 0; x < 16; x++) {
        const d = Math.hypot(x + 0.5 - 8, y + 0.5 - 8) / 8;
        const a = Math.max(0, 1 - d);
        if (a > 0) p.set(x, y, 0xffffff, Math.round(255 * Math.pow(a, 1.6)));
      }
  });
  atlas.add('white', 1, (p) => p.fill(0xffffff));
  atlas.add('cursor', 1, (p) => {
    for (const [x, y, dx, dy] of [[0, 0, 1, 1], [15, 0, -1, 1], [0, 15, 1, -1], [15, 15, -1, -1]]) {
      for (let i = 0; i < 4; i++) {
        p.set(x + dx * i, y, 0xffffff);
        p.set(x, y + dy * i, 0xffffff);
      }
    }
  });

  return atlas;
}
