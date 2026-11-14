import type { GL } from './gl';
import { Texture } from './texture';
import type { SpriteBatch } from './spriteBatch';

const FIRST = 32;
const LAST = 126;
const COLS = 16;

/**
 * Bitmap font rasterized once into a glyph atlas (ASCII + German umlauts),
 * rendered through the SpriteBatch like any other sprite.
 */
export class BitmapFont {
  readonly texture: Texture;
  readonly glyphW: number;
  readonly glyphH: number;
  private readonly uvs = new Map<string, Float32Array>();

  constructor(gl: GL, px = 16, family = 'ui-monospace, Menlo, Consolas, monospace') {
    const chars: string[] = [];
    for (let c = FIRST; c <= LAST; c++) chars.push(String.fromCharCode(c));
    chars.push(...'äöüÄÖÜß'.split(''));

    const canvas = document.createElement('canvas');
    const ctx0 = canvas.getContext('2d')!;
    const font = `bold ${px}px ${family}`;
    ctx0.font = font;
    this.glyphW = Math.ceil(ctx0.measureText('M').width) + 2;
    this.glyphH = px + 6;
    const rows = Math.ceil(chars.length / COLS);
    canvas.width = COLS * this.glyphW;
    canvas.height = rows * this.glyphH;
    const ctx = canvas.getContext('2d')!;
    ctx.font = font;
    ctx.textBaseline = 'middle';
    ctx.textAlign = 'center';
    ctx.fillStyle = '#fff';
    chars.forEach((ch, i) => {
      const x = (i % COLS) * this.glyphW;
      const y = Math.floor(i / COLS) * this.glyphH;
      ctx.fillText(ch, x + this.glyphW / 2, y + this.glyphH / 2 + 1);
      this.uvs.set(
        ch,
        new Float32Array([
          x / canvas.width,
          y / canvas.height,
          (x + this.glyphW) / canvas.width,
          (y + this.glyphH) / canvas.height,
        ]),
      );
    });
    this.texture = Texture.fromSource(gl, canvas, canvas.width, canvas.height, { filter: 'linear' });
  }

  /** Width in world px for a given scale (world px per glyph pixel). */
  measure(text: string, scale: number): number {
    return text.length * (this.glyphW - 3) * scale;
  }

  /** Draws text centred at (x, y) with a 1px drop shadow. */
  draw(batch: SpriteBatch, text: string, x: number, y: number, scale: number, color = 0xffffffff, shadow = 0xc0000000): void {
    const adv = (this.glyphW - 3) * scale;
    const w = this.glyphW * scale;
    const h = this.glyphH * scale;
    let cx = x - this.measure(text, scale) / 2 + adv / 2;
    const prevSnap = batch.pixelSnap;
    batch.pixelSnap = false;
    for (const ch of text) {
      const uv = this.uvs.get(ch) ?? this.uvs.get('?')!;
      if (ch !== ' ') {
        if (shadow) batch.draw(this.texture, cx + scale, y + scale, w, h, uv, shadow);
        batch.draw(this.texture, cx, y, w, h, uv, color);
      }
      cx += adv;
    }
    batch.pixelSnap = prevSnap;
  }
}
