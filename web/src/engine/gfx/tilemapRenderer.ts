import { hash2 } from '../core/rng';
import { CHUNK_AREA, CHUNK_SIZE, TILE_SIZE, type Chunk } from '../world/chunk';
import type { TileLight, TileRegistry } from '../world/tiles';
import type { World } from '../world/world';
import type { SpriteAtlas } from './atlas';
import type { Camera2D } from './camera';
import { bindUnitQuad, gpuStats, setBlend, type GL } from './gl';
import { GLSL_VIEW, Shader } from './shader';
import type { Texture } from './texture';

const VS = /* glsl */ `#version 300 es
precision highp float;
layout(location = 0) in vec2 a_corner;
layout(location = 1) in vec2 i_tile;    // local tile x,y (0..31)
layout(location = 2) in vec2 i_anim;    // frame count, flags
layout(location = 3) in float i_sprite; // atlas cell index
layout(location = 4) in vec4 i_tint;
${GLSL_VIEW}
uniform vec2 u_chunkOrigin;
uniform float u_tileSize;
uniform float u_atlasCols;
uniform float u_cellUv;
uniform float u_time;
out vec2 v_uv;
out vec3 v_tint;
out vec2 v_world;
flat out float v_flags;
void main() {
  vec2 world = u_chunkOrigin + (i_tile + a_corner) * u_tileSize;
  gl_Position = worldToClip(world);
  float frames = max(i_anim.x, 1.0);
  float idx = i_sprite + mod(floor(u_time * 3.0), frames);
  vec2 cell = vec2(mod(idx, u_atlasCols), floor(idx / u_atlasCols));
  v_uv = (cell + a_corner) * u_cellUv;
  v_tint = i_tint.rgb;
  v_world = world;
  v_flags = i_anim.y;
}`;

const FS = /* glsl */ `#version 300 es
precision highp float; // must match the vertex shader for the shared u_time uniform
uniform sampler2D u_atlas;
uniform float u_time;
in vec2 v_uv;
in vec3 v_tint;
in vec2 v_world;
flat in float v_flags;
out vec4 o_color;
void main() {
  vec4 c = texture(u_atlas, v_uv);
  if (c.a < 0.5) discard;
  vec3 col = c.rgb * v_tint;
  if (mod(v_flags, 2.0) >= 1.0) {
    // liquids: slow moving caustic shimmer in world space (seamless across tiles)
    float s = sin(v_world.x * 0.19 + u_time * 1.7) * sin(v_world.y * 0.23 - u_time * 1.3);
    col *= 1.0 + 0.09 * s;
  }
  o_color = vec4(col, 1.0);
}`;

const STRIDE = 12; // x,y,frames,flags (u8) | sprite (u16) pad | tint rgba (u8)
const FLAG_LIQUID = 1;

export interface PlacedLight extends TileLight {
  /** World px (centre). */
  x: number;
  y: number;
  shadows?: boolean;
}

interface ChunkMesh {
  vao: WebGLVertexArrayObject;
  buffer: WebGLBuffer;
  count: number;
  version: number;
  lastUsed: number;
  lights: PlacedLight[];
  /** The chunk object this mesh was built from (chunks are re-created after unloading). */
  chunk: Chunk | null;
}

interface SpriteInfo {
  base: number;
  count: number;
  animated: boolean;
}

/**
 * Renders the tile world. Every chunk becomes one static instance buffer (one draw call),
 * rebuilt only when the chunk's version changes. Animation happens in the vertex shader.
 */
export class TilemapRenderer {
  private readonly shader: Shader;
  private readonly meshes = new Map<string, ChunkMesh>();
  private readonly scratch = new DataView(new ArrayBuffer(CHUNK_AREA * 2 * STRIDE));
  private readonly sprite: SpriteInfo[] = [];
  private readonly face: (SpriteInfo | null)[] = [];
  private readonly under: number[] = [];
  private frame = 0;
  /** Meshes rebuilt during the last frame (debug stat). */
  rebuilds = 0;

  constructor(
    private readonly gl: GL,
    private readonly quad: WebGLBuffer,
    private readonly world: World,
    private readonly atlas: SpriteAtlas,
    private readonly atlasTexture: Texture,
  ) {
    this.shader = new Shader(gl, VS, FS, 'tilemap');
    this.resolveSprites(world.registry);
  }

  get meshCount(): number {
    return this.meshes.size;
  }

  private resolveSprites(reg: TileRegistry): void {
    const info = (name: string, animated: boolean): SpriteInfo => ({
      base: this.atlas.index(name),
      count: this.atlas.count(name),
      animated,
    });
    for (const def of reg.defs) {
      this.sprite[def.id] = info(def.sprite, !!def.animated);
      this.face[def.id] = def.face ? info(def.face, !!def.animated) : null;
      this.under[def.id] = def.under === undefined ? -1 : def.under === 'auto' ? -2 : reg.id(def.under);
    }
  }

  /** Ground tile to show beneath an `under: 'auto'` tile (e.g. a torch placed anywhere). */
  private autoGround(wx: number, wy: number): number {
    const reg = this.world.registry;
    const n = [this.world.getTile(wx, wy + 1), this.world.getTile(wx - 1, wy), this.world.getTile(wx + 1, wy), this.world.getTile(wx, wy - 1)];
    for (const t of n) {
      if (reg.solidTable[t] || this.under[t] === -2) continue;
      return this.under[t] >= 0 ? this.under[t] : t;
    }
    return reg.defaultGround;
  }

  private build(chunk: Chunk, mesh: ChunkMesh | undefined): ChunkMesh {
    const gl = this.gl;
    const reg = this.world.registry;
    const dv = this.scratch;
    let n = 0;
    const lights: PlacedLight[] = [];

    const emit = (lx: number, ly: number, s: SpriteInfo, h: number, jitter: number, flags: number) => {
      const o = n * STRIDE;
      dv.setUint8(o, lx);
      dv.setUint8(o + 1, ly);
      dv.setUint8(o + 2, s.animated ? s.count : 1);
      dv.setUint8(o + 3, flags);
      dv.setUint16(o + 4, s.animated ? s.base : s.base + (h % s.count), true);
      const b = Math.round(255 * (1 - jitter * (((h >>> 12) & 255) / 255)));
      dv.setUint8(o + 8, b);
      dv.setUint8(o + 9, b);
      dv.setUint8(o + 10, b);
      dv.setUint8(o + 11, 255);
      n++;
    };

    for (let ly = 0; ly < CHUNK_SIZE; ly++) {
      for (let lx = 0; lx < CHUNK_SIZE; lx++) {
        const id = chunk.tiles[(ly << 5) | lx];
        const def = reg.defs[id];
        const wx = chunk.tileX + lx;
        const wy = chunk.tileY + ly;
        const h = hash2(0x51f15e, wx, wy);
        let underId = this.under[id];
        if (underId === -2) underId = this.autoGround(wx, wy);
        if (underId >= 0) {
          const ud = reg.defs[underId];
          emit(lx, ly, this.sprite[underId], h, ud.jitter ?? 0, ud.liquid ? FLAG_LIQUID : 0);
        }
        let s = this.sprite[id];
        const face = this.face[id];
        if (face && !this.face[this.world.getTile(wx, wy + 1)]) s = face;
        emit(lx, ly, s, hash2(0x7a11, wx, wy), def.jitter ?? 0, def.liquid ? FLAG_LIQUID : 0);
        if (def.light) {
          lights.push({ ...def.light, x: (wx + 0.5) * TILE_SIZE, y: (wy + 0.5) * TILE_SIZE, shadows: true });
        }
      }
    }

    if (!mesh) {
      const vao = gl.createVertexArray()!;
      const buffer = gl.createBuffer()!;
      gl.bindVertexArray(vao);
      bindUnitQuad(gl, this.quad);
      gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
      const attr = (loc: number, size: number, type: number, norm: boolean, off: number) => {
        gl.enableVertexAttribArray(loc);
        gl.vertexAttribPointer(loc, size, type, norm, STRIDE, off);
        gl.vertexAttribDivisor(loc, 1);
      };
      attr(1, 2, gl.UNSIGNED_BYTE, false, 0);
      attr(2, 2, gl.UNSIGNED_BYTE, false, 2);
      attr(3, 1, gl.UNSIGNED_SHORT, false, 4);
      attr(4, 4, gl.UNSIGNED_BYTE, true, 8);
      gl.bindVertexArray(null);
      mesh = { vao, buffer, count: 0, version: -1, lastUsed: 0, lights, chunk: null };
    }
    gl.bindBuffer(gl.ARRAY_BUFFER, mesh.buffer);
    gl.bufferData(gl.ARRAY_BUFFER, new Uint8Array(dv.buffer, 0, n * STRIDE), gl.STATIC_DRAW);
    mesh.count = n;
    mesh.version = chunk.version;
    mesh.lights = lights;
    mesh.chunk = chunk;
    this.rebuilds++;
    return mesh;
  }

  private visibleChunks(camera: Camera2D, marginTiles: number): [number, number, number, number] {
    const b = camera.bounds(marginTiles * TILE_SIZE);
    const cs = CHUNK_SIZE * TILE_SIZE;
    return [Math.floor(b.x0 / cs), Math.floor(b.y0 / cs), Math.floor(b.x1 / cs), Math.floor(b.y1 / cs)];
  }

  /** Lights emitted by tiles near the view (from cached meshes). */
  collectLights(camera: Camera2D, out: PlacedLight[]): void {
    const [x0, y0, x1, y1] = this.visibleChunks(camera, 12);
    for (let cy = y0; cy <= y1; cy++)
      for (let cx = x0; cx <= x1; cx++) {
        const m = this.ensure(cx, cy);
        for (const l of m.lights) out.push(l);
      }
  }

  private ensure(cx: number, cy: number): ChunkMesh {
    const chunk = this.world.getChunk(cx, cy);
    let mesh = this.meshes.get(chunk.key);
    if (!mesh || mesh.version !== chunk.version || mesh.chunk !== chunk) {
      mesh = this.build(chunk, mesh);
      this.meshes.set(chunk.key, mesh);
    }
    mesh.lastUsed = this.frame;
    return mesh;
  }

  render(camera: Camera2D, time: number): void {
    const gl = this.gl;
    this.frame++;
    this.rebuilds = 0;
    const [x0, y0, x1, y1] = this.visibleChunks(camera, 1);
    const s = this.shader
      .use()
      .vec2('u_cam', camera.relX, camera.relY)
      .vec2('u_viewport', camera.viewportWidth, camera.viewportHeight)
      .float('u_zoom', camera.zoom)
      .float('u_tileSize', TILE_SIZE)
      .float('u_atlasCols', this.atlas.cols)
      .float('u_cellUv', this.atlas.cell / this.atlas.size)
      .float('u_time', time)
      .int('u_atlas', 0);
    this.atlasTexture.bind(0);
    setBlend(gl, 'none');
    const cs = CHUNK_SIZE * TILE_SIZE;
    for (let cy = y0; cy <= y1; cy++) {
      for (let cx = x0; cx <= x1; cx++) {
        const mesh = this.ensure(cx, cy);
        if (mesh.count === 0) continue;
        s.vec2('u_chunkOrigin', cx * cs - camera.originX, cy * cs - camera.originY);
        gl.bindVertexArray(mesh.vao);
        gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, mesh.count);
        gpuStats.drawCalls++;
        gpuStats.instances += mesh.count;
      }
    }
    gl.bindVertexArray(null);
    this.evict();
  }

  /** Frees GPU buffers of chunks not drawn for a while. */
  private evict(): void {
    if (this.frame % 60 !== 0) return;
    for (const [key, m] of this.meshes) {
      if (this.frame - m.lastUsed > 300) {
        this.gl.deleteBuffer(m.buffer);
        this.gl.deleteVertexArray(m.vao);
        this.meshes.delete(key);
      }
    }
  }
}
