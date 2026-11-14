import { describe, expect, it } from 'vitest';
import { SnapshotInterpolator, type EntityState, type Snapshot } from '../src/engine';
import { LocalServer } from '../src/game/sim/localServer';

const ent = (id: number, x: number, y: number): EntityState => ({ id, kind: 'player', sprite: 'hero', x, y, name: 'a', hp: 10, maxHp: 10, tint: 0, facing: 1 });
const snap = (time: number, entities: EntityState[]): Snapshot => ({ tick: Math.round(time * 10), time, entities });

describe('SnapshotInterpolator', () => {
  it('interpolates between the bracketing snapshots', () => {
    const it0 = new SnapshotInterpolator(0.1);
    it0.push(snap(1.0, [ent(1, 0, 0)]), 1.0);
    it0.push(snap(1.1, [ent(1, 10, 0)]), 1.1);
    // local 1.15 -> render time 1.05 = halfway
    const out = it0.sample(1.15);
    expect(out.get(1)!.x).toBeCloseTo(5, 5);
    expect(out.get(1)!.moving).toBe(true);
  });

  it('holds the newest state when starved and ignores stale packets', () => {
    const it0 = new SnapshotInterpolator(0.1);
    it0.push(snap(1.0, [ent(1, 0, 0)]), 1.0);
    it0.push(snap(1.1, [ent(1, 4, 0)]), 1.1);
    it0.push(snap(1.05, [ent(1, 99, 0)]), 1.12); // out of order
    expect(it0.sample(5).get(1)!.x).toBe(4);
  });

  it('adds entities that appear and drops ones that vanish', () => {
    const it0 = new SnapshotInterpolator(0);
    it0.push(snap(1, [ent(1, 0, 0), ent(2, 0, 0)]), 1);
    it0.push(snap(2, [ent(1, 1, 0), ent(3, 5, 5)]), 1);
    const out = it0.sample(1.5);
    expect([...out.keys()].sort()).toEqual([1, 3]);
  });
});

describe('LocalServer', () => {
  it('welcomes a client, streams snapshots and syncs tile changes', () => {
    const server = new LocalServer(1337, { bots: 3, monsters: 4 });
    const a = server.connect();
    const b = server.connect();
    a.send({ type: 'hello', name: 'Alice' });
    b.send({ type: 'hello', name: 'Bob' });
    const got: string[] = [];
    let snapshots = 0;
    for (let i = 0; i < 60; i++) {
      server.update(1 / 60);
      for (const m of a.poll()) {
        got.push(m.type);
        if (m.type === 'snapshot') {
          snapshots++;
          expect(m.snapshot.entities.some((e) => e.name === 'Bob')).toBe(true);
        }
      }
      b.poll();
    }
    expect(got[0]).toBe('welcome');
    expect(snapshots).toBeGreaterThanOrEqual(8);

    const { x, y } = server.spawn;
    a.send({ type: 'setTile', x: x + 1, y, tile: server.T.TORCH });
    let synced = false;
    for (let i = 0; i < 30; i++) {
      server.update(1 / 60);
      for (const m of b.poll()) if (m.type === 'tiles' && m.tiles[0].tile === server.T.TORCH) synced = true;
    }
    expect(synced).toBe(true);
    expect(server.world.getTile(x + 1, y)).toBe(server.T.TORCH);
  });

  it('rejects implausible moves', () => {
    const server = new LocalServer(1337, { bots: 0, monsters: 0 });
    const a = server.connect();
    a.send({ type: 'hello', name: 'Eve' });
    for (let i = 0; i < 10; i++) server.update(0.05);
    a.send({ type: 'move', x: server.spawn.x + 50, y: server.spawn.y, facing: 1 });
    let me: { x: number } | undefined;
    for (let i = 0; i < 10; i++) {
      server.update(0.05);
      for (const m of a.poll()) if (m.type === 'snapshot') me = m.snapshot.entities.find((e) => e.name === 'Eve');
    }
    expect(me!.x).toBe(server.spawn.x);
  });
});
