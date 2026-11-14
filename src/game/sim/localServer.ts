import {
  Rng, TileRegistry, World, hexToPacked, hsl,
  type ClientMessage, type Connection, type EntityKind, type EntityState, type ServerMessage, type TileDiff,
} from '../../engine';
import { ADVENTURER_VARIANTS } from '../content/art';
import { CHAT_LINES, randomName } from '../content/names';
import { registerTiles, type TileIds } from '../content/tiles';
import { OverworldGenerator, findSpawn } from '../content/worldgen';

interface ServerEntity {
  id: number;
  kind: EntityKind;
  sprite: string;
  name: string;
  /** Tile the entity is moving from / to; position is interpolated in between. */
  fromX: number;
  fromY: number;
  tx: number;
  ty: number;
  t: number;
  dur: number;
  hp: number;
  maxHp: number;
  tint: number;
  facing: number;
  homeX: number;
  homeY: number;
  dirX: number;
  dirY: number;
  wait: number;
  cooldown: number;
  chatIn: number;
  stepTime: number;
  client: LocalClient | null;
}

interface Queued<T> {
  at: number;
  msg: T;
}

const SNAPSHOT_INTERVAL = 0.1; // 10 Hz
const AOI = 48; // tiles: interest-management radius per client
const DIRS = [[1, 0], [-1, 0], [0, 1], [0, -1]];

/** In-process stand-in for a WebSocket connection, with simulated latency and ordering. */
export class LocalClient implements Connection {
  playerId = -1;
  readonly toClient: Queued<ServerMessage>[] = [];
  readonly toServer: Queued<ClientMessage>[] = [];
  private lastIn = 0;
  private lastOut = 0;

  constructor(private readonly server: LocalServer) {}

  send(msg: ClientMessage): void {
    this.lastOut = Math.max(this.lastOut, this.server.time + this.server.latency());
    this.toServer.push({ at: this.lastOut, msg });
  }

  deliver(msg: ServerMessage): void {
    this.lastIn = Math.max(this.lastIn, this.server.time + this.server.latency());
    this.toClient.push({ at: this.lastIn, msg });
  }

  poll(): ServerMessage[] {
    const now = this.server.time;
    let n = 0;
    while (n < this.toClient.length && this.toClient[n].at <= now) n++;
    return this.toClient.splice(0, n).map((q) => q.msg);
  }

  /** Current simulated one-way latency in ms (for the HUD). */
  get pingMs(): number {
    return Math.round(this.server.baseLatency * 2000);
  }
}

/**
 * Authoritative game server simulation (runs in the browser for the demo).
 * Owns its own World generated from the same seed - only diffs and entity states are sent.
 */
export class LocalServer {
  readonly world: World;
  readonly T: TileIds;
  readonly spawn: { x: number; y: number };
  time = 0;
  baseLatency = 0.045;
  private tick = 0;
  private snapAcc = 0;
  private nextId = 1;
  private readonly rng: Rng;
  private readonly entities = new Map<number, ServerEntity>();
  private readonly clients: LocalClient[] = [];
  private readonly respawns: { at: number }[] = [];

  constructor(
    readonly seed: number,
    opts: { bots?: number; monsters?: number } = {},
  ) {
    const reg = new TileRegistry();
    this.T = registerTiles(reg);
    this.world = new World(reg, new OverworldGenerator(seed, this.T));
    this.world.trackExploration = false;
    this.rng = new Rng(seed ^ 0x5e4e4);
    this.spawn = findSpawn(this.world, 0, 0);

    for (let i = 0; i < (opts.bots ?? 14); i++) {
      const p = this.randomFloor(this.spawn.x, this.spawn.y, 14, false);
      const v = this.rng.int(0, ADVENTURER_VARIANTS - 1);
      const e = this.addEntity('player', `adventurer${v}`, randomName(this.rng), p.x, p.y, 20, 0xffffffff);
      e.chatIn = this.rng.range(5, 40);
    }
    for (let i = 0; i < (opts.monsters ?? 30); i++) this.spawnMonster();
  }

  latency(): number {
    return this.baseLatency + this.rng.next() * 0.03;
  }

  connect(): LocalClient {
    const c = new LocalClient(this);
    this.clients.push(c);
    return c;
  }

  private addEntity(kind: EntityKind, sprite: string, name: string, x: number, y: number, hp: number, tint: number): ServerEntity {
    const e: ServerEntity = {
      id: this.nextId++, kind, sprite, name, fromX: x, fromY: y, tx: x, ty: y, t: 1, dur: 1,
      hp, maxHp: hp, tint, facing: 1, homeX: x, homeY: y, dirX: 1, dirY: 0, wait: 0, cooldown: 0,
      chatIn: 1e9, stepTime: 0.3, client: null,
    };
    this.entities.set(e.id, e);
    return e;
  }

  private randomFloor(cx: number, cy: number, r: number, allowCave: boolean): { x: number; y: number } {
    for (let i = 0; i < 200; i++) {
      const x = cx + this.rng.int(-r, r);
      const y = cy + this.rng.int(-r, r);
      if (this.world.isSolid(x, y)) continue;
      const roofed = this.world.getChunk(x >> 5, y >> 5).roof[((y & 31) << 5) | (x & 31)] > 0;
      if (roofed && !allowCave) continue;
      return { x, y };
    }
    return { ...this.spawn };
  }

  private spawnMonster(): void {
    const anchors = [...this.entities.values()].filter((e) => e.kind === 'player');
    const a = anchors.length ? this.rng.pick(anchors) : null;
    const p = this.randomFloor(a?.tx ?? this.spawn.x, a?.ty ?? this.spawn.y, 40, true);
    const cave = this.world.getChunk(p.x >> 5, p.y >> 5).roof[((p.y & 31) << 5) | (p.x & 31)] > 0;
    if (cave) {
      if (this.rng.chance(0.5)) {
        const e = this.addEntity('monster', 'bat', 'Hoehlenfledermaus', p.x, p.y, 6, 0xffffffff);
        e.stepTime = 0.2;
      } else {
        const e = this.addEntity('monster', 'skeleton', 'Skelett', p.x, p.y, 16, 0xffffffff);
        e.stepTime = 0.45;
      }
    } else {
      const hue = this.rng.pick([0.33, 0.36, 0.55, 0.0, 0.8]);
      const c = hsl(hue, 0.65, 0.55);
      const e = this.addEntity('monster', 'slime', 'Schleim', p.x, p.y, 10, hexToPacked(c));
      e.stepTime = 0.5;
    }
  }

  private broadcast(msg: ServerMessage): void {
    for (const c of this.clients) c.deliver(msg);
  }

  private handle(client: LocalClient, msg: ClientMessage): void {
    const me = this.entities.get(client.playerId);
    switch (msg.type) {
      case 'hello': {
        const e = this.addEntity('player', 'hero', msg.name.slice(0, 16) || 'Held', this.spawn.x, this.spawn.y, 30, 0xffffffff);
        e.client = client;
        client.playerId = e.id;
        client.deliver({
          type: 'welcome', playerId: e.id, seed: this.seed, spawnX: this.spawn.x, spawnY: this.spawn.y,
          time: this.time, tiles: this.world.allChanges(),
        });
        break;
      }
      case 'move':
        if (!me) return;
        // A real server validates speed and collision here.
        if (Math.abs(msg.x - me.tx) + Math.abs(msg.y - me.ty) > 2 || this.world.isSolid(msg.x, msg.y)) return;
        me.fromX = me.tx;
        me.fromY = me.ty;
        me.tx = msg.x;
        me.ty = msg.y;
        me.t = 0;
        me.dur = 0.13;
        me.facing = msg.facing;
        break;
      case 'setTile': {
        if (!me || Math.abs(msg.x - me.tx) > 2 || Math.abs(msg.y - me.ty) > 2) return;
        if (msg.tile < 0 || msg.tile >= this.world.registry.defs.length) return;
        if (this.world.setTile(msg.x, msg.y, msg.tile)) this.broadcast({ type: 'tiles', tiles: [{ x: msg.x, y: msg.y, tile: msg.tile }] });
        break;
      }
      case 'attack': {
        const target = this.entities.get(msg.targetId);
        if (!me || !target || target.kind !== 'monster') return;
        const p = this.pos(target);
        if (Math.max(Math.abs(p.x - me.tx), Math.abs(p.y - me.ty)) > 1.6) return;
        this.damage(target, me, this.rng.int(3, 7));
        break;
      }
      case 'chat':
        if (me) this.broadcast({ type: 'chat', fromId: me.id, name: me.name, text: msg.text.slice(0, 120) });
        break;
    }
  }

  private damage(target: ServerEntity, source: ServerEntity, amount: number): void {
    target.hp -= amount;
    const killed = target.hp <= 0;
    this.broadcast({ type: 'hit', targetId: target.id, sourceId: source.id, amount, killed });
    if (!killed) return;
    if (target.kind === 'monster') {
      this.entities.delete(target.id);
      this.respawns.push({ at: this.time + this.rng.range(6, 14) });
    } else {
      target.hp = target.maxHp;
      if (target.client) {
        target.fromX = target.tx = this.spawn.x;
        target.fromY = target.ty = this.spawn.y;
        target.client.deliver({ type: 'respawn', x: this.spawn.x, y: this.spawn.y });
      }
    }
  }

  private pos(e: ServerEntity): { x: number; y: number } {
    const k = Math.min(1, e.t / e.dur);
    return { x: e.fromX + (e.tx - e.fromX) * k, y: e.fromY + (e.ty - e.fromY) * k };
  }

  private tryStep(e: ServerEntity, dx: number, dy: number): boolean {
    const nx = e.tx + dx;
    const ny = e.ty + dy;
    if (this.world.isSolid(nx, ny)) return false;
    e.fromX = e.tx;
    e.fromY = e.ty;
    e.tx = nx;
    e.ty = ny;
    e.t = 0;
    e.dur = e.stepTime;
    if (dx !== 0) e.facing = dx;
    return true;
  }

  private think(e: ServerEntity, dt: number): void {
    e.t += dt;
    e.cooldown -= dt;
    if (e.client) {
      if (e.hp < e.maxHp && this.tick % 60 === 0) e.hp++;
      return;
    }
    if (e.kind === 'player') {
      e.chatIn -= dt;
      if (e.chatIn <= 0) {
        e.chatIn = this.rng.range(20, 60);
        this.broadcast({ type: 'chat', fromId: e.id, name: e.name, text: this.rng.pick(CHAT_LINES) });
      }
    }
    if (e.t < e.dur) return;
    if (e.wait > 0) {
      e.wait -= dt;
      return;
    }

    if (e.kind === 'monster') {
      // chase the nearest client player within 7 tiles
      let best: ServerEntity | null = null;
      let bestD = 7;
      for (const o of this.entities.values()) {
        if (!o.client) continue;
        const d = Math.max(Math.abs(o.tx - e.tx), Math.abs(o.ty - e.ty));
        if (d < bestD) {
          bestD = d;
          best = o;
        }
      }
      if (best) {
        const dx = best.tx - e.tx;
        const dy = best.ty - e.ty;
        if (Math.abs(dx) + Math.abs(dy) <= 1) {
          if (e.cooldown <= 0) {
            e.cooldown = 1.3;
            e.facing = dx !== 0 ? Math.sign(dx) : e.facing;
            this.damage(best, e, this.rng.int(1, e.sprite === 'skeleton' ? 4 : 2));
          }
          return;
        }
        const sx = Math.sign(dx);
        const sy = Math.sign(dy);
        const first = Math.abs(dx) > Math.abs(dy) ? [sx, 0] : [0, sy];
        const second = Math.abs(dx) > Math.abs(dy) ? [0, sy] : [sx, 0];
        if (this.tryStep(e, first[0], first[1]) || (second[0] + second[1] !== 0 && this.tryStep(e, second[0], second[1]))) return;
      }
    }

    // wander with direction persistence, pulled back towards home
    const homeD = Math.abs(e.tx - e.homeX) + Math.abs(e.ty - e.homeY);
    if (homeD > 26 && this.rng.chance(0.5)) {
      e.dirX = Math.sign(e.homeX - e.tx);
      e.dirY = e.dirX === 0 ? Math.sign(e.homeY - e.ty) : 0;
    } else if (this.rng.chance(e.sprite === 'bat' ? 0.5 : 0.22)) {
      [e.dirX, e.dirY] = this.rng.pick(DIRS);
    }
    if (!this.tryStep(e, e.dirX, e.dirY)) {
      [e.dirX, e.dirY] = this.rng.pick(DIRS);
      e.wait = this.rng.range(0.1, 0.4);
    } else if (this.rng.chance(e.kind === 'player' ? 0.08 : 0.15)) {
      e.wait = this.rng.range(0.5, 2.5);
    }
  }

  private state(e: ServerEntity): EntityState {
    const p = this.pos(e);
    return { id: e.id, kind: e.kind, sprite: e.sprite, name: e.name, x: p.x, y: p.y, hp: Math.max(0, e.hp), maxHp: e.maxHp, tint: e.tint, facing: e.facing };
  }

  update(dt: number): void {
    this.time += dt;
    this.tick++;
    for (const c of this.clients) {
      let n = 0;
      while (n < c.toServer.length && c.toServer[n].at <= this.time) n++;
      for (const q of c.toServer.splice(0, n)) this.handle(c, q.msg);
    }
    for (const e of this.entities.values()) this.think(e, dt);
    for (let i = this.respawns.length - 1; i >= 0; i--) {
      if (this.respawns[i].at <= this.time) {
        this.respawns.splice(i, 1);
        this.spawnMonster();
      }
    }

    this.snapAcc += dt;
    if (this.snapAcc >= SNAPSHOT_INTERVAL) {
      this.snapAcc -= SNAPSHOT_INTERVAL;
      for (const c of this.clients) {
        const me = this.entities.get(c.playerId);
        if (!me) continue;
        const entities: EntityState[] = [];
        for (const e of this.entities.values()) {
          if (Math.abs(e.tx - me.tx) <= AOI && Math.abs(e.ty - me.ty) <= AOI) entities.push(this.state(e));
        }
        c.deliver({ type: 'snapshot', snapshot: { tick: this.tick, time: this.time, entities } });
      }
    }
  }

  /** Tile changes a late joiner must apply on top of the seed. */
  changes(): TileDiff[] {
    return this.world.allChanges();
  }
}
