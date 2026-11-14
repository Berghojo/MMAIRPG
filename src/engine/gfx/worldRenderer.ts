import { CHUNK_MASK, CHUNK_SHIFT, TILE_SIZE } from '../world/chunk';
import type { FieldOfView } from '../world/fov';
import type { World } from '../world/world';
import type { SpriteAtlas } from './atlas';
import type { Camera2D } from './camera';
import { createUnitQuad, gpuStats, setBlend, type GL } from './gl';
import { LightRenderer } from './lightRenderer';
import { Shader } from './shader';
import { SpriteBatch } from './spriteBatch';
import { RenderTarget, Texture } from './texture';
import { TilemapRenderer, type PlacedLight } from './tilemapRenderer';

const FULLSCREEN_VS = /* glsl */ `#version 300 es
out vec2 v_uv;
void main() {
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  v_uv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}`;

const COMPOSITE_FS = /* glsl */ `#version 300 es
precision highp float;
uniform sampler2D u_scene;
uniform sampler2D u_light;
uniform sampler2D u_tileInfo;   // r occluder, g visible, b roof, a explored
uniform vec2 u_cam;
uniform vec2 u_viewport;
uniform float u_zoom;
uniform vec2 u_infoOrigin;
uniform float u_infoSize;
uniform float u_tileSize;
uniform vec3 u_ambientSky;
uniform vec3 u_ambientCave;
uniform float u_lighting;
uniform float u_memoryLight;
uniform float u_time;
in vec2 v_uv;
out vec4 o_color;

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

void main() {
  vec3 scene = texture(u_scene, v_uv).rgb;
  vec2 world = u_cam + vec2(v_uv.x - 0.5, 0.5 - v_uv.y) * u_viewport / u_zoom;
  vec4 info = texture(u_tileInfo, (world - u_infoOrigin) / (u_tileSize * u_infoSize));

  vec3 light = vec3(1.0);
  if (u_lighting > 0.5) {
    vec3 ambient = mix(u_ambientSky, u_ambientCave, info.b);
    light = ambient + texture(u_light, v_uv).rgb * 2.0;
  }
  vec3 lit = scene * light;
  // soft shoulder for over-bright areas
  lit = lit / (1.0 + max(lit - 0.85, 0.0) * 0.6);

  // Separate visible / explored channels: the soft (bilinear) edge between visible and
  // unexplored never passes through the "remembered" look.
  float visible = smoothstep(0.15, 0.85, info.g);
  float remembered = clamp(info.a - visible, 0.0, 1.0);
  float lum = dot(scene, vec3(0.299, 0.587, 0.114));
  vec3 memory = vec3(lum) * vec3(0.42, 0.47, 0.62) * u_memoryLight * (1.0 - 0.65 * info.b);
  vec3 col = lit * visible + memory * remembered;

  vec2 q = v_uv - 0.5;
  col *= 1.0 - dot(q, q) * 0.55;
  col += (hash(gl_FragCoord.xy + fract(u_time) * 61.0) - 0.5) / 255.0;
  o_color = vec4(col, 1.0);
}`;

export interface RenderSettings {
  lighting: boolean;
  fog: boolean;
  ambientSky: [number, number, number];
  ambientCave: [number, number, number];
}

export interface RenderHooks {
  /** World-space content affected by light and fog (entities, particles). */
  drawScene(batch: SpriteBatch): void;
  /** Screen-overlay content drawn after composition (name tags, damage numbers). */
  drawOverlay(batch: SpriteBatch): void;
}

const INFO_SIZE = 192; // tiles per side of the occlusion/visibility window
const RECENTER = 24;

/**
 * Frame orchestration:
 *   1. scene pass   -> tiles + sprites into an offscreen target
 *   2. light pass   -> additive lights with shadows into a half-res target
 *   3. composite    -> scene * (ambient + light), fog of war, vignette, dither
 *   4. overlay pass -> UI in world space on top
 */
export class WorldRenderer {
  readonly batch: SpriteBatch;
  readonly tilemap: TilemapRenderer;
  readonly settings: RenderSettings = {
    lighting: true,
    fog: true,
    ambientSky: [1, 1, 1],
    ambientCave: [0.05, 0.05, 0.08],
  };
  /** Field of view used for fog of war (optional). */
  fov: FieldOfView | null = null;
  lightCount = 0;

  private readonly quad: WebGLBuffer;
  private readonly lights: LightRenderer;
  private readonly composite: Shader;
  private readonly emptyVao: WebGLVertexArrayObject;
  private readonly scene: RenderTarget;
  private readonly lightTarget: RenderTarget;
  private readonly info: Texture;
  private readonly infoData = new Uint8Array(INFO_SIZE * INFO_SIZE * 4);
  private infoOriginX = Number.NaN;
  private infoOriginY = 0;
  private infoDirty = true;
  private lastFovVersion = -1;
  private readonly lightList: PlacedLight[] = [];

  constructor(
    private readonly gl: GL,
    private readonly world: World,
    readonly atlas: SpriteAtlas,
    readonly atlasTexture: Texture,
  ) {
    this.quad = createUnitQuad(gl);
    this.batch = new SpriteBatch(gl, this.quad);
    this.tilemap = new TilemapRenderer(gl, this.quad, world, atlas, atlasTexture);
    this.lights = new LightRenderer(gl, this.quad);
    this.composite = new Shader(gl, FULLSCREEN_VS, COMPOSITE_FS, 'composite');
    this.emptyVao = gl.createVertexArray()!;
    this.scene = new RenderTarget(gl, 4, 4, 'nearest');
    this.lightTarget = new RenderTarget(gl, 2, 2, 'linear');
    this.info = new Texture(gl, INFO_SIZE, INFO_SIZE, { filter: 'linear', format: 'rgba8' }, this.infoData);
    world.onTileChanged(() => (this.infoDirty = true));
  }

  /** Force a rebuild of the occlusion / visibility window (e.g. after toggling fog). */
  invalidateTileInfo(): void {
    this.infoDirty = true;
  }

  private resize(w: number, h: number): void {
    if (this.scene.width !== w || this.scene.height !== h) {
      this.scene.resize(w, h);
      this.lightTarget.resize(Math.ceil(w / 2), Math.ceil(h / 2));
    }
  }

  private updateTileInfo(camera: Camera2D): void {
    const ctx = Math.floor(camera.renderX / TILE_SIZE);
    const cty = Math.floor(camera.renderY / TILE_SIZE);
    const half = INFO_SIZE / 2;
    const recenter =
      Number.isNaN(this.infoOriginX) ||
      Math.abs(ctx - (this.infoOriginX + half)) > RECENTER ||
      Math.abs(cty - (this.infoOriginY + half)) > RECENTER;
    const fovChanged = this.fov !== null && this.fov.version !== this.lastFovVersion;
    if (!recenter && !fovChanged && !this.infoDirty) return;
    if (recenter) {
      this.infoOriginX = ctx - half;
      this.infoOriginY = cty - half;
    }
    this.infoDirty = false;
    this.lastFovVersion = this.fov?.version ?? -1;

    const reg = this.world.registry;
    const fov = this.settings.fog ? this.fov : null;
    const d = this.infoData;
    const ox = this.infoOriginX;
    const oy = this.infoOriginY;
    // Iterate chunk by chunk to avoid a map lookup per tile.
    for (let y = 0; y < INFO_SIZE; ) {
      const wy = oy + y;
      const rows = Math.min(INFO_SIZE - y, 32 - (wy & CHUNK_MASK));
      for (let x = 0; x < INFO_SIZE; ) {
        const wx = ox + x;
        const cols = Math.min(INFO_SIZE - x, 32 - (wx & CHUNK_MASK));
        const chunk = this.world.getChunk(wx >> CHUNK_SHIFT, wy >> CHUNK_SHIFT);
        for (let j = 0; j < rows; j++) {
          const ly = (wy + j) & CHUNK_MASK;
          for (let i = 0; i < cols; i++) {
            const lx = (wx + i) & CHUNK_MASK;
            const ci = (ly << CHUNK_SHIFT) | lx;
            const o = ((y + j) * INFO_SIZE + x + i) * 4;
            d[o] = reg.shadowTable[chunk.tiles[ci]] ? 255 : 0;
            d[o + 1] = !fov || fov.isVisible(wx + i, wy + j) ? 255 : 0;
            d[o + 2] = chunk.roof[ci];
            d[o + 3] = !fov || chunk.explored[ci] ? 255 : 0;
          }
        }
        x += cols;
      }
      y += rows;
    }
    this.info.upload(d);
  }

  render(camera: Camera2D, time: number, extraLights: readonly PlacedLight[], hooks: RenderHooks): void {
    const gl = this.gl;
    gpuStats.reset();
    const w = gl.drawingBufferWidth;
    const h = gl.drawingBufferHeight;
    this.resize(w, h);
    camera.prepare(w, h);
    this.updateTileInfo(camera);
    const infoOx = this.infoOriginX * TILE_SIZE - camera.originX;
    const infoOy = this.infoOriginY * TILE_SIZE - camera.originY;

    // 1. scene
    this.scene.bind();
    gl.clearColor(0, 0, 0, 1);
    gl.clear(gl.COLOR_BUFFER_BIT);
    this.tilemap.render(camera, time);
    this.batch.begin(camera);
    hooks.drawScene(this.batch);
    this.batch.end();

    // 2. lights (half resolution)
    this.lightTarget.bind();
    gl.clearColor(0, 0, 0, 1);
    gl.clear(gl.COLOR_BUFFER_BIT);
    if (this.settings.lighting) {
      const list = this.lightList;
      list.length = 0;
      this.tilemap.collectLights(camera, list);
      for (const l of extraLights) list.push(l);
      this.lightCount = list.length;
      this.lights.render(list, camera, this.info, infoOx, infoOy, TILE_SIZE, time);
    }

    // 3. composite to screen
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, w, h);
    setBlend(gl, 'none');
    const s = this.settings;
    this.composite
      .use()
      .int('u_scene', 0)
      .int('u_light', 1)
      .int('u_tileInfo', 2)
      .vec2('u_cam', camera.relX, camera.relY)
      .vec2('u_viewport', w, h)
      .float('u_zoom', camera.zoom)
      .vec2('u_infoOrigin', infoOx, infoOy)
      .float('u_infoSize', INFO_SIZE)
      .float('u_tileSize', TILE_SIZE)
      .vec3('u_ambientSky', ...s.ambientSky)
      .vec3('u_ambientCave', ...s.ambientCave)
      .float('u_lighting', s.lighting ? 1 : 0)
      .float('u_memoryLight', s.lighting ? 0.3 + 0.45 * (0.3 * s.ambientSky[0] + 0.59 * s.ambientSky[1] + 0.11 * s.ambientSky[2]) : 0.75)
      .float('u_time', time);
    this.scene.texture.bind(0);
    this.lightTarget.texture.bind(1);
    this.info.bind(2);
    gl.bindVertexArray(this.emptyVao);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.bindVertexArray(null);
    gpuStats.drawCalls++;

    // 4. overlay
    this.batch.begin(camera);
    hooks.drawOverlay(this.batch);
    this.batch.end();
  }
}
