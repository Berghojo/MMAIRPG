import type { EntityState, Snapshot } from './protocol';

export interface InterpolatedEntity extends EntityState {
  /** True while the position changed between the two bracketing snapshots. */
  moving: boolean;
}

/**
 * Entity interpolation: remote entities are displayed slightly in the past
 * (`delay` seconds) and blended between the two snapshots around that time.
 * This hides network jitter and the low server tick rate.
 */
export class SnapshotInterpolator {
  private readonly buffer: Snapshot[] = [];
  /** Estimated (serverTime - localTime). */
  private offset = 0;
  private hasOffset = false;

  constructor(public delay = 0.12) {}

  get size(): number {
    return this.buffer.length;
  }

  push(s: Snapshot, localTime: number): void {
    const off = s.time - localTime;
    if (!this.hasOffset) {
      this.offset = off;
      this.hasOffset = true;
    } else {
      // Track the clock slowly, but jump forward immediately if packets arrive earlier.
      this.offset = off > this.offset ? off : this.offset + (off - this.offset) * 0.05;
    }
    const b = this.buffer;
    if (b.length && s.time <= b[b.length - 1].time) return; // out of order / duplicate
    b.push(s);
    if (b.length > 64) b.shift();
  }

  /** Server time currently being displayed. */
  renderTime(localTime: number): number {
    return localTime + this.offset - this.delay;
  }

  sample(localTime: number, out: Map<number, InterpolatedEntity> = new Map()): Map<number, InterpolatedEntity> {
    out.clear();
    const b = this.buffer;
    if (b.length === 0) return out;
    const t = this.renderTime(localTime);

    // Drop snapshots that are no longer needed (keep the one right before t).
    while (b.length > 2 && b[1].time <= t) b.shift();

    const last = b[b.length - 1];
    let a = b[0];
    let c = b[0];
    if (t >= last.time) {
      a = c = last; // starved: hold the newest state (no extrapolation)
    } else if (t > b[0].time) {
      for (let i = 0; i < b.length - 1; i++) {
        if (b[i].time <= t && t <= b[i + 1].time) {
          a = b[i];
          c = b[i + 1];
          break;
        }
      }
    }
    const span = c.time - a.time;
    const k = span > 0 ? Math.min(1, Math.max(0, (t - a.time) / span)) : 0;
    const prev = new Map<number, EntityState>();
    for (const e of a.entities) prev.set(e.id, e);
    for (const e of c.entities) {
      const p = prev.get(e.id);
      if (!p) {
        out.set(e.id, { ...e, moving: false });
        continue;
      }
      out.set(e.id, {
        ...e,
        x: p.x + (e.x - p.x) * k,
        y: p.y + (e.y - p.y) * k,
        hp: k < 0.5 ? p.hp : e.hp,
        moving: p.x !== e.x || p.y !== e.y,
      });
    }
    return out;
  }
}
