// Recursive shadowcasting (Bjoern Bergstroem), 8 octants.
const MULT = [
  [1, 0, 0, -1, -1, 0, 0, 1],
  [0, 1, -1, 0, 0, -1, 1, 0],
  [0, 1, 1, 0, 0, -1, -1, 0],
  [1, 0, 0, 1, -1, 0, 0, -1],
];

/** Field of view around an origin, stored in a small local grid. */
export class FieldOfView {
  readonly size: number;
  readonly visible: Uint8Array;
  originX = 0;
  originY = 0;
  /** Bumped on every recompute. */
  version = 0;
  private isOpaque: (x: number, y: number) => boolean = () => false;
  private onVisible: ((x: number, y: number) => void) | null = null;

  constructor(readonly radius: number) {
    this.size = radius * 2 + 1;
    this.visible = new Uint8Array(this.size * this.size);
  }

  compute(ox: number, oy: number, isOpaque: (x: number, y: number) => boolean, onVisible?: (x: number, y: number) => void): void {
    this.visible.fill(0);
    this.originX = ox;
    this.originY = oy;
    this.isOpaque = isOpaque;
    this.onVisible = onVisible ?? null;
    this.mark(ox, oy);
    for (let oct = 0; oct < 8; oct++) {
      this.cast(1, 1, 0, MULT[0][oct], MULT[1][oct], MULT[2][oct], MULT[3][oct]);
    }
    this.version++;
  }

  isVisible(x: number, y: number): boolean {
    const lx = x - this.originX + this.radius;
    const ly = y - this.originY + this.radius;
    if (lx < 0 || ly < 0 || lx >= this.size || ly >= this.size) return false;
    return this.visible[ly * this.size + lx] === 1;
  }

  private mark(x: number, y: number): void {
    const i = (y - this.originY + this.radius) * this.size + (x - this.originX + this.radius);
    if (this.visible[i] === 0) {
      this.visible[i] = 1;
      this.onVisible?.(x, y);
    }
  }

  private cast(row: number, start: number, end: number, xx: number, xy: number, yx: number, yy: number): void {
    if (start < end) return;
    const r = this.radius;
    const r2 = (r + 0.5) * (r + 0.5);
    let newStart = 0;
    for (let j = row; j <= r; j++) {
      let dx = -j - 1;
      const dy = -j;
      let blocked = false;
      while (dx <= 0) {
        dx++;
        const X = this.originX + dx * xx + dy * xy;
        const Y = this.originY + dx * yx + dy * yy;
        const lSlope = (dx - 0.5) / (dy + 0.5);
        const rSlope = (dx + 0.5) / (dy - 0.5);
        if (start < rSlope) continue;
        if (end > lSlope) break;
        if (dx * dx + dy * dy <= r2) this.mark(X, Y);
        const opaque = this.isOpaque(X, Y);
        if (blocked) {
          if (opaque) {
            newStart = rSlope;
            continue;
          }
          blocked = false;
          start = newStart;
        } else if (opaque && j < r) {
          blocked = true;
          this.cast(j + 1, start, lSlope, xx, xy, yx, yy);
          newStart = rSlope;
        }
      }
      if (blocked) break;
    }
  }
}
