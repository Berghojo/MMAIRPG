import {
  BitmapFont, Engine, FieldOfView, ParticleSystem, SnapshotInterpolator, TILE_SIZE, TileRegistry, World, WorldRenderer,
  clamp, damp, gpuStats, hashString, hexToPacked, lerp, packColor, smoothstep,
  type Connection, type InterpolatedEntity, type PlacedLight, type ServerMessage, type SpriteBatch, type Texture,
} from '../engine';
import { buildAtlas } from './content/art';
import { registerTiles, type TileIds } from './content/tiles';
import { OverworldGenerator } from './content/worldgen';
import { LocalServer, type LocalClient } from './sim/localServer';
import { Hud } from './ui/hud';

interface FloatingText {
  x: number;
  y: number;
  text: string;
  color: number;
  age: number;
}

const DAY_LENGTH = 300; // seconds per full day
const MOVE_TIME = 0.13;

/** Client: prediction for the own player, interpolation for everyone else, rendering. */
export class Game {
  private readonly world: World;
  private readonly T: TileIds;
  private readonly renderer: WorldRenderer;
  private readonly atlasTex: Texture;
  private readonly font: BitmapFont;
  private readonly particles = new ParticleSystem();
  private readonly fov = new FieldOfView(24);
  private readonly interp = new SnapshotInterpolator(0.12);
  private readonly remote = new Map<number, InterpolatedEntity>();
  private readonly hud: Hud;
  private readonly server: LocalServer;
  private readonly conn: Connection & LocalClient;
  private readonly mapColors: Uint32Array;

  private playerId = -1;
  private readonly player = {
    name: 'Held', x: 0, y: 0, fromX: 0, fromY: 0, t: 1, facing: 1, fx: 0, fy: 1,
    hp: 30, maxHp: 30, attackCd: 0, lunge: 0, anim: 0,
  };
  private readonly flash = new Map<number, number>();
  private readonly bubbles = new Map<number, { text: string; age: number }>();
  private readonly texts: FloatingText[] = [];
  private clock = 0;
  private dayOffset = DAY_LENGTH * 0.42;
  private timeScale = 1;
  private mapTimer = 0;
  private unloadTimer = 0;
  private visibleLights: PlacedLight[] = [];

  constructor(
    private readonly engine: Engine,
    hudRoot: HTMLElement,
    readonly seed: number,
    playerName: string,
  ) {
    const reg = new TileRegistry();
    this.T = registerTiles(reg);
    this.world = new World(reg, new OverworldGenerator(seed, this.T));
    const atlas = buildAtlas(seed);
    this.atlasTex = atlas.createTexture(engine.gl);
    this.renderer = new WorldRenderer(engine.gl, this.world, atlas, this.atlasTex);
    this.renderer.fov = this.fov;
    this.font = new BitmapFont(engine.gl, 16);
    this.mapColors = new Uint32Array(256);
    reg.defs.forEach((d) => (this.mapColors[d.id] = hexToPacked(d.mapColor)));

    this.hud = new Hud(hudRoot);
    this.hud.onChat = (text) => this.conn.send({ type: 'chat', text });
    this.hud.onChatFocus = (f) => (engine.input.enabled = !f);

    // "Connect" to the server and wait for the welcome message.
    this.server = new LocalServer(seed);
    this.conn = this.server.connect();
    this.player.name = playerName;
    this.conn.send({ type: 'hello', name: playerName });
    for (let i = 0; i < 40 && this.playerId < 0; i++) {
      this.server.update(0.02);
      this.processMessages();
    }
    this.hud.addLog(`Willkommen in der Welt #${seed}!`, 'sys');
  }

  // ------------------------------------------------------------------ network

  private processMessages(): void {
    for (const msg of this.conn.poll()) this.onMessage(msg);
  }

  private onMessage(msg: ServerMessage): void {
    switch (msg.type) {
      case 'welcome':
        this.playerId = msg.playerId;
        for (const t of msg.tiles) this.world.setTile(t.x, t.y, t.tile);
        this.teleport(msg.spawnX, msg.spawnY);
        break;
      case 'snapshot': {
        this.interp.push(msg.snapshot, this.clock);
        const me = msg.snapshot.entities.find((e) => e.id === this.playerId);
        if (me) {
          this.player.hp = me.hp;
          this.player.maxHp = me.maxHp;
        }
        break;
      }
      case 'tiles':
        for (const t of msg.tiles) this.world.setTile(t.x, t.y, t.tile);
        this.recomputeFov();
        break;
      case 'hit': {
        const pos = msg.targetId === this.playerId ? { x: this.player.x, y: this.player.y } : this.remote.get(msg.targetId);
        if (!pos) break;
        this.flash.set(msg.targetId, 0.18);
        const mine = msg.targetId === this.playerId;
        this.texts.push({ x: (pos.x + 0.5) * TILE_SIZE, y: pos.y * TILE_SIZE, text: `-${msg.amount}`, color: mine ? 0xff5050 : 0xffe080, age: 0 });
        this.burst((pos.x + 0.5) * TILE_SIZE, (pos.y + 0.5) * TILE_SIZE, mine ? [220, 40, 40] : [255, 220, 120], msg.killed ? 26 : 8);
        if (msg.killed && !mine) this.hud.addLog(`${(pos as InterpolatedEntity).name ?? 'Monster'} besiegt!`, 'sys');
        break;
      }
      case 'chat':
        this.hud.addLog(`${msg.name}: ${msg.text}`);
        this.bubbles.set(msg.fromId, { text: msg.text, age: 0 });
        break;
      case 'respawn':
        this.hud.addLog('Du wurdest besiegt und bist am Startpunkt erwacht.', 'warn');
        this.teleport(msg.x, msg.y);
        break;
    }
  }

  private teleport(x: number, y: number): void {
    const p = this.player;
    p.x = p.fromX = x;
    p.y = p.fromY = y;
    p.t = 1;
    this.engine.camera.x = (x + 0.5) * TILE_SIZE;
    this.engine.camera.y = (y + 0.5) * TILE_SIZE;
    this.recomputeFov();
  }

  private recomputeFov(): void {
    this.fov.compute(
      this.player.x,
      this.player.y,
      (x, y) => this.world.isOpaque(x, y),
      (x, y) => this.world.markExplored(x, y),
    );
  }

  // ------------------------------------------------------------------ update

  update(dt: number): void {
    const input = this.engine.input;
    this.clock += dt;
    this.dayOffset += dt * (this.timeScale - 1);
    this.server.update(dt);
    this.processMessages();
    this.interp.sample(this.clock, this.remote);
    this.remote.delete(this.playerId);

    // toggles
    if (input.wasPressed('KeyL')) this.renderer.settings.lighting = !this.renderer.settings.lighting;
    if (input.wasPressed('KeyF')) {
      this.renderer.settings.fog = !this.renderer.settings.fog;
      this.renderer.invalidateTileInfo();
    }
    if (input.wasPressed('KeyN')) this.timeScale = this.timeScale === 1 ? 30 : 1;
    if (input.wasPressed('KeyH')) this.hud.toggleStats();
    const wheel = input.consumeWheel();
    if (wheel || input.wasPressed('Equal', 'NumpadAdd', 'Minus', 'NumpadSubtract')) {
      const dir = wheel ? -wheel : input.wasPressed('Equal', 'NumpadAdd') ? 1 : -1;
      this.engine.cssZoom = clamp(this.engine.cssZoom + dir, 1, 8);
      this.engine.applyZoom();
    }

    this.updatePlayer(dt);

    for (const [id, t] of this.flash) {
      if (t - dt <= 0) this.flash.delete(id);
      else this.flash.set(id, t - dt);
    }
    for (const [id, b] of this.bubbles) if ((b.age += dt) > 5) this.bubbles.delete(id);
    for (let i = this.texts.length - 1; i >= 0; i--) {
      const t = this.texts[i];
      t.age += dt;
      t.y -= dt * 14;
      if (t.age > 1.1) this.texts.splice(i, 1);
    }
    this.particles.update(dt);

    const cam = this.engine.camera;
    const p = this.player;
    const k = Math.min(1, p.t / MOVE_TIME);
    cam.x = damp(cam.x, (lerp(p.fromX, p.x, k) + 0.5) * TILE_SIZE, 10, dt);
    cam.y = damp(cam.y, (lerp(p.fromY, p.y, k) + 0.5) * TILE_SIZE, 10, dt);

    this.unloadTimer += dt;
    if (this.unloadTimer > 3) {
      this.unloadTimer = 0;
      this.world.unloadFar(p.x >> 5, p.y >> 5, 10);
    }
    input.endFrame();
  }

  private roofAt(x: number, y: number): number {
    return this.world.getChunk(x >> 5, y >> 5).roof[((y & 31) << 5) | (x & 31)];
  }

  private monsterAt(x: number, y: number): InterpolatedEntity | undefined {
    for (const e of this.remote.values()) if (e.kind === 'monster' && Math.round(e.x) === x && Math.round(e.y) === y) return e;
    return undefined;
  }

  private updatePlayer(dt: number): void {
    const input = this.engine.input;
    const p = this.player;
    p.t += dt;
    p.attackCd -= dt;
    p.lunge = Math.max(0, p.lunge - dt * 5);
    if (p.t < MOVE_TIME) p.anim += dt;

    if (p.t >= MOVE_TIME) {
      if (p.fromX !== p.x || p.fromY !== p.y) {
        p.fromX = p.x;
        p.fromY = p.y;
      }
      let dx = 0;
      let dy = 0;
      if (input.isDown('KeyW', 'ArrowUp')) dy = -1;
      else if (input.isDown('KeyS', 'ArrowDown')) dy = 1;
      else if (input.isDown('KeyA', 'ArrowLeft')) dx = -1;
      else if (input.isDown('KeyD', 'ArrowRight')) dx = 1;
      if (dx || dy) {
        p.fx = dx;
        p.fy = dy;
        if (dx) p.facing = dx;
        const tx = p.x + dx;
        const ty = p.y + dy;
        const target = this.monsterAt(tx, ty);
        if (target) {
          if (p.attackCd <= 0) {
            p.attackCd = 0.35;
            p.lunge = 1;
            this.conn.send({ type: 'attack', targetId: target.id });
          }
        } else if (!this.world.isSolid(tx, ty)) {
          p.fromX = p.x;
          p.fromY = p.y;
          p.x = tx;
          p.y = ty;
          p.t = 0;
          this.conn.send({ type: 'move', x: tx, y: ty, facing: p.facing });
          this.recomputeFov();
          if (Math.random() < 0.5) this.dust((p.fromX + 0.5) * TILE_SIZE, (p.fromY + 0.9) * TILE_SIZE);
        }
      }
    }

    if (input.wasPressed('Space', 'KeyE')) this.dig();
    if (input.wasPressed('KeyT')) this.placeTorch();
  }

  private facingTile(): { x: number; y: number } {
    return { x: this.player.x + this.player.fx, y: this.player.y + this.player.fy };
  }

  private changeTile(x: number, y: number, tile: number): void {
    // client-side prediction; the server echoes the authoritative change
    this.world.setTile(x, y, tile);
    this.conn.send({ type: 'setTile', x, y, tile });
    this.recomputeFov();
  }

  private dig(): void {
    const T = this.T;
    const { x, y } = this.facingTile();
    const t = this.world.getTile(x, y);
    const result: Record<number, number> = {
      [T.ROCK_WALL]: T.ROCK_FLOOR, [T.CRYSTAL]: T.ROCK_FLOOR, [T.STONE_WALL]: T.STONE_FLOOR, [T.WALL_TORCH]: T.STONE_FLOOR,
      [T.TREE]: T.GRASS, [T.PINE]: T.GRASS, [T.TALL_GRASS]: T.GRASS, [T.FLOWERS]: T.GRASS, [T.BONES]: T.ROCK_FLOOR,
      [T.TORCH]: T.DIRT,
    };
    const next = result[t];
    if (next === undefined) return;
    this.changeTile(x, y, next);
    const color: [number, number, number] = t === T.TREE || t === T.PINE ? [70, 140, 60] : t === T.CRYSTAL ? [90, 216, 255] : [140, 130, 120];
    this.burst((x + 0.5) * TILE_SIZE, (y + 0.5) * TILE_SIZE, color, 14);
  }

  private placeTorch(): void {
    const { x, y } = this.facingTile();
    const t = this.world.getTile(x, y);
    if (this.world.registry.solidTable[t] || this.world.registry.defs[t].liquid) return;
    this.changeTile(x, y, this.T.TORCH);
  }

  private burst(x: number, y: number, [r, g, b]: [number, number, number], n: number): void {
    for (let i = 0; i < n; i++) {
      const a = Math.random() * Math.PI * 2;
      const s = 20 + Math.random() * 50;
      this.particles.emit({ x, y, vx: Math.cos(a) * s, vy: Math.sin(a) * s - 20, gravity: 120, drag: 3, life: 0.4 + Math.random() * 0.4, size: 2 + Math.random() * 2, r, g, b });
    }
  }

  private dust(x: number, y: number): void {
    for (let i = 0; i < 3; i++)
      this.particles.emit({ x: x + (Math.random() - 0.5) * 6, y, vx: (Math.random() - 0.5) * 10, vy: -8, life: 0.45, size: 3, grow: 1.8, r: 190, g: 175, b: 150, drag: 2 });
  }

  // ------------------------------------------------------------------ render

  /** 0..1 daylight and sky ambient colour for the current time of day. */
  private sky(): { daylight: number; ambient: [number, number, number]; hours: number } {
    const t = (((this.clock + this.dayOffset) / DAY_LENGTH) % 1 + 1) % 1; // 0 = midnight, 0.5 = noon
    const sun = -Math.cos(t * Math.PI * 2);
    const daylight = smoothstep(-0.3, 0.35, sun);
    const dusk = Math.max(0, 1 - Math.abs(sun) * 3.5);
    const night: [number, number, number] = [0.07, 0.09, 0.2];
    const day: [number, number, number] = [1.0, 0.98, 0.94];
    const ambient = night.map((n, i) => lerp(n, day[i], daylight)) as [number, number, number];
    ambient[0] += dusk * 0.22;
    ambient[1] += dusk * 0.06;
    ambient[2] -= dusk * 0.04;
    return { daylight, ambient, hours: t * 24 };
  }

  render(frameDt: number): void {
    const cam = this.engine.camera;
    const p = this.player;
    const sky = this.sky();
    this.renderer.settings.ambientSky = sky.ambient;
    const night = 1 - sky.daylight;

    const k = Math.min(1, p.t / MOVE_TIME);
    const px = (lerp(p.fromX, p.x, k) + 0.5) * TILE_SIZE;
    const py = (lerp(p.fromY, p.y, k) + 0.5) * TILE_SIZE;

    const lights: PlacedLight[] = [];
    // the hero carries a lantern; it only matters at night or underground
    const underground = this.roofAt(p.x, p.y) / 255;
    const lantern = Math.max(night, underground);
    if (lantern > 0.05) lights.push({ x: px, y: py - 4, color: 0xffd8a8, radius: 4 + lantern * 4, intensity: lantern * 1.05, flicker: 0.5 });
    for (const e of this.remote.values()) {
      if (!this.fov.isVisible(Math.round(e.x), Math.round(e.y))) continue;
      const ex = (e.x + 0.5) * TILE_SIZE;
      const ey = (e.y + 0.5) * TILE_SIZE;
      if (e.kind === 'player' && night > 0.25) lights.push({ x: ex, y: ey - 4, color: 0xffb070, radius: 6, intensity: night * 0.9, flicker: 1 });
      if (e.sprite === 'slime') {
        const c = e.tint;
        lights.push({ x: ex, y: ey, color: ((c & 255) << 16) | (((c >> 8) & 255) << 8) | ((c >> 16) & 255), radius: 2.5, intensity: 0.6, shadows: false });
      }
    }

    // embers rising from visible torches
    this.visibleLights.length = 0;
    this.renderer.tilemap.collectLights(cam, this.visibleLights);
    for (const l of this.visibleLights) {
      if (l.flicker !== 1 || Math.random() > frameDt * 4) continue;
      if (!this.fov.isVisible(Math.floor(l.x / TILE_SIZE), Math.floor(l.y / TILE_SIZE))) continue;
      this.particles.emit({ x: l.x + (Math.random() - 0.5) * 4, y: l.y - 4, vx: (Math.random() - 0.5) * 8, vy: -14 - Math.random() * 10, life: 1 + Math.random(), size: 1.5, r: 255, g: 170, b: 70, additive: true });
    }

    this.renderer.render(cam, this.clock, lights, {
      drawScene: (b) => this.drawEntities(b, px, py),
      drawOverlay: (b) => this.drawOverlay(b, px, py),
    });

    this.mapTimer -= frameDt;
    if (this.mapTimer <= 0) {
      this.mapTimer = 0.3;
      const dots = [{ x: p.x, y: p.y, color: '#fff' }];
      for (const e of this.remote.values())
        if (this.fov.isVisible(Math.round(e.x), Math.round(e.y)))
          dots.push({ x: Math.round(e.x), y: Math.round(e.y), color: e.kind === 'monster' ? '#ff5050' : '#5ad8ff' });
      this.hud.drawMinimap(this.world, this.fov, p.x, p.y, this.mapColors, dots);
      const h = Math.floor(sky.hours);
      const m = Math.floor((sky.hours - h) * 60);
      this.hud.setStats([
        `${this.engine.fps} FPS  (${this.engine.frameMs.toFixed(1)} ms CPU)`,
        `Draw Calls ${gpuStats.drawCalls}  Instanzen ${gpuStats.instances}`,
        `Chunks ${this.world.loadedChunks}  Meshes ${this.renderer.tilemap.meshCount}  Lichter ${this.renderer.lightCount}`,
        `Entities ${this.remote.size + 1}  Partikel ${this.particles.count}`,
        `Pos ${p.x}, ${p.y}  Zoom ${cam.zoom}x  Seed ${this.seed}`,
        `Zeit ${String(h).padStart(2, '0')}:${String(m).padStart(2, '0')}${this.timeScale > 1 ? ' (Zeitraffer)' : ''}  Ping ~${this.conn.pingMs} ms`,
        `HP ${p.hp}/${p.maxHp}`,
      ]);
    }
  }

  private drawEntities(batch: SpriteBatch, px: number, py: number): void {
    const atlas = this.renderer.atlas;
    const tex = this.atlasTex;
    const p = this.player;
    type D = { x: number; y: number; sprite: string; frame: number; facing: number; tint: number; id: number; hover: number };
    const list: D[] = [];
    const lunge = Math.sin(p.lunge * Math.PI) * 4;
    list.push({
      x: px + p.fx * lunge, y: py + p.fy * lunge, sprite: 'hero', frame: p.t < MOVE_TIME ? Math.floor(p.anim * 8) % 2 : 0,
      facing: p.facing, tint: 0xffffffff, id: this.playerId, hover: 0,
    });
    for (const e of this.remote.values()) {
      if (!this.fov.isVisible(Math.round(e.x), Math.round(e.y))) continue;
      const bat = e.sprite === 'bat';
      const t = this.clock + e.id;
      list.push({
        x: (e.x + 0.5) * TILE_SIZE, y: (e.y + 0.5) * TILE_SIZE, sprite: e.sprite,
        frame: bat ? Math.floor(t * 8) % 2 : e.moving || e.sprite === 'slime' ? Math.floor(t * (e.sprite === 'slime' ? 3 : 7)) % 2 : 0,
        facing: e.facing, tint: e.tint, id: e.id, hover: bat ? 5 + Math.sin(t * 5) * 2 : 0,
      });
    }
    list.sort((a, b) => a.y - b.y);
    const shadowUv = atlas.uvOf('shadow');
    for (const d of list) batch.draw(tex, d.x, d.y, TILE_SIZE, TILE_SIZE, shadowUv, d.hover ? 0x80ffffff : 0xffffffff);
    for (const d of list) {
      const flash = (this.flash.get(d.id) ?? 0) > 0;
      const tint = flash ? packColor(255, 90, 90) : d.tint;
      batch.draw(tex, d.x, d.y - d.hover, TILE_SIZE * (d.facing < 0 ? -1 : 1), TILE_SIZE, atlas.uvOf(d.sprite, d.frame), tint);
    }
    this.particles.draw(batch, tex, atlas.uvOf('spark'));
  }

  private drawOverlay(batch: SpriteBatch, px: number, py: number): void {
    const atlas = this.renderer.atlas;
    const tex = this.atlasTex;
    const cam = this.engine.camera;
    const scale = (0.62 * this.engine.dpr) / cam.zoom;
    const white = atlas.uvOf('white');

    // facing-tile cursor
    const f = this.facingTile();
    const pulse = 0.35 + 0.2 * Math.sin(this.clock * 6);
    batch.draw(tex, (f.x + 0.5) * TILE_SIZE, (f.y + 0.5) * TILE_SIZE, TILE_SIZE, TILE_SIZE, atlas.uvOf('cursor'), packColor(255, 255, 255, Math.round(pulse * 255)));

    const bar = (x: number, y: number, hp: number, max: number) => {
      const w = 14;
      batch.draw(tex, x, y, w + 2, 3, white, 0xb0000000);
      const k = clamp(hp / max, 0, 1);
      const col = k > 0.5 ? packColor(90, 210, 90) : k > 0.25 ? packColor(230, 190, 60) : packColor(230, 60, 60);
      batch.draw(tex, x - (w * (1 - k)) / 2, y, w * k, 1.6, white, col);
    };
    const label = (text: string, x: number, y: number, color: number) => this.font.draw(batch, text, x, y, scale, color);

    batch.pixelSnap = false;
    for (const e of this.remote.values()) {
      if (!this.fov.isVisible(Math.round(e.x), Math.round(e.y))) continue;
      const x = (e.x + 0.5) * TILE_SIZE;
      const top = e.y * TILE_SIZE - (e.sprite === 'bat' ? 6 : 0);
      if (e.kind === 'player') label(e.name, x, top - 4, packColor(150, 220, 255));
      if (e.hp < e.maxHp || e.kind === 'monster') bar(x, top - (e.kind === 'player' ? 10 : 2), e.hp, e.maxHp);
      const bubble = this.bubbles.get(e.id);
      if (bubble) this.drawBubble(batch, bubble.text, x, top - 18);
    }
    label(this.player.name, px, py - TILE_SIZE / 2 - 4, packColor(255, 240, 180));
    if (this.player.hp < this.player.maxHp) bar(px, py - TILE_SIZE / 2 - 10, this.player.hp, this.player.maxHp);
    const own = this.bubbles.get(this.playerId);
    if (own) this.drawBubble(batch, own.text, px, py - TILE_SIZE / 2 - 18);
    for (const t of this.texts) {
      const a = Math.round(255 * clamp(1.4 - t.age * 1.3, 0, 1));
      this.font.draw(batch, t.text, t.x, t.y, scale * 1.2, hexToPacked(t.color, a), packColor(0, 0, 0, a));
    }
    batch.pixelSnap = true;
  }

  private drawBubble(batch: SpriteBatch, text: string, x: number, y: number): void {
    const scale = (0.55 * this.engine.dpr) / this.engine.camera.zoom;
    const shown = text.length > 34 ? text.slice(0, 33) + '…' : text;
    const w = this.font.measure(shown, scale) + 6 * scale * 2;
    const h = this.font.glyphH * scale;
    batch.draw(this.atlasTex, x, y, w, h, this.renderer.atlas.uvOf('white'), packColor(250, 248, 235, 225));
    this.font.draw(batch, shown, x, y, scale, packColor(30, 28, 40), 0);
  }
}

/** Parses `?seed=` (number or text) from the URL. */
export function seedFromUrl(): number {
  const s = new URLSearchParams(location.search).get('seed');
  if (!s) return 1337;
  return /^\d+$/.test(s) ? Number(s) >>> 0 : hashString(s);
}
