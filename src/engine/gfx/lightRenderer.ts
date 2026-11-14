import type { Camera2D } from './camera';
import { bindUnitQuad, gpuStats, setBlend, type GL } from './gl';
import { GLSL_VIEW, Shader } from './shader';
import type { Texture } from './texture';
import type { PlacedLight } from './tilemapRenderer';

const VS = /* glsl */ `#version 300 es
precision highp float;
layout(location = 0) in vec2 a_corner;
layout(location = 1) in vec4 i_light;  // x, y, radius(px), flicker seed
layout(location = 2) in vec4 i_color;  // rgb, intensity
layout(location = 3) in vec2 i_extra;  // flicker amount, shadows
${GLSL_VIEW}
uniform float u_time;
out vec2 v_world;
flat out vec3 v_light;    // centre xy, radius
flat out vec3 v_color;
flat out float v_shadows;
void main() {
  vec2 world = i_light.xy + (a_corner * 2.0 - 1.0) * i_light.z;
  gl_Position = worldToClip(world);
  float seed = i_light.w;
  float f = sin(u_time * 11.0 + seed) * 0.5 + sin(u_time * 17.3 + seed * 2.1) * 0.3 + sin(u_time * 4.1 + seed * 0.7) * 0.2;
  float flicker = 1.0 + i_extra.x * 0.13 * f;
  v_world = world;
  v_light = vec3(i_light.xy, i_light.z * (1.0 + i_extra.x * 0.03 * f));
  v_color = i_color.rgb * i_color.a * flicker;
  v_shadows = i_extra.y;
}`;

const FS = /* glsl */ `#version 300 es
precision highp float;
uniform sampler2D u_tileInfo;  // r = occluder
uniform vec2 u_infoOrigin;     // world px (origin relative) of texel (0,0)
uniform float u_infoSize;      // texels (tiles) per side
uniform float u_tileSize;
in vec2 v_world;
flat in vec3 v_light;
flat in vec3 v_color;
flat in float v_shadows;
out vec4 o_color;

float occluder(ivec2 t) {
  int n = int(u_infoSize);
  if (t.x < 0 || t.y < 0 || t.x >= n || t.y >= n) return 0.0;
  return texelFetch(u_tileInfo, t, 0).r;
}

void main() {
  float dist = length(v_light.xy - v_world);
  float r = v_light.z;
  if (dist >= r) discard;
  float a = 1.0 - dist / r;
  float att = a * a * (0.35 + 0.65 * a) + 0.12 * smoothstep(0.75, 1.0, a);

  float vis = 1.0;
  if (v_shadows > 0.5) {
    // March through the tile occlusion grid from the fragment towards the light.
    vec2 fragT = (v_world - u_infoOrigin) / u_tileSize;
    vec2 lightT = (v_light.xy - u_infoOrigin) / u_tileSize;
    ivec2 fragTile = ivec2(floor(fragT));
    ivec2 lightTile = ivec2(floor(lightT));
    float len = length(lightT - fragT);
    int steps = int(ceil(len * 3.0));
    for (int i = 1; i < 96; i++) {
      if (i >= steps) break;
      vec2 p = mix(fragT, lightT, float(i) / float(steps));
      ivec2 t = ivec2(floor(p));
      if (t == fragTile || t == lightTile) continue;
      vis *= 1.0 - occluder(t);
      if (vis < 0.02) discard;
    }
  }
  // Stored at half scale so the 8-bit buffer can hold 2x over-bright light.
  o_color = vec4(v_color * att * vis * 0.5, 1.0);
}`;

const FLOATS = 10;

/** Additive, instanced point lights with tile-raymarched hard shadows. */
export class LightRenderer {
  private readonly shader: Shader;
  private readonly vao: WebGLVertexArrayObject;
  private readonly buffer: WebGLBuffer;
  private data = new Float32Array(FLOATS * 1024);

  constructor(
    private readonly gl: GL,
    quad: WebGLBuffer,
  ) {
    this.shader = new Shader(gl, VS, FS, 'light');
    this.vao = gl.createVertexArray()!;
    gl.bindVertexArray(this.vao);
    bindUnitQuad(gl, quad);
    this.buffer = gl.createBuffer()!;
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buffer);
    const stride = FLOATS * 4;
    const attr = (loc: number, size: number, off: number) => {
      gl.enableVertexAttribArray(loc);
      gl.vertexAttribPointer(loc, size, gl.FLOAT, false, stride, off);
      gl.vertexAttribDivisor(loc, 1);
    };
    attr(1, 4, 0);
    attr(2, 4, 16);
    attr(3, 2, 32);
    gl.bindVertexArray(null);
  }

  render(
    lights: readonly PlacedLight[],
    camera: Camera2D,
    tileInfo: Texture,
    infoOriginX: number,
    infoOriginY: number,
    tileSize: number,
    time: number,
  ): void {
    if (lights.length === 0) return;
    const gl = this.gl;
    if (this.data.length < lights.length * FLOATS) this.data = new Float32Array(lights.length * FLOATS * 2);
    const b = camera.bounds();
    let n = 0;
    const d = this.data;
    for (const l of lights) {
      const r = l.radius * tileSize;
      if (l.x + r < b.x0 || l.x - r > b.x1 || l.y + r < b.y0 || l.y - r > b.y1) continue;
      const o = n * FLOATS;
      d[o] = l.x - camera.originX;
      d[o + 1] = l.y - camera.originY;
      d[o + 2] = r;
      d[o + 3] = ((l.x * 0.37 + l.y * 0.71) % 100) | 0;
      d[o + 4] = ((l.color >> 16) & 255) / 255;
      d[o + 5] = ((l.color >> 8) & 255) / 255;
      d[o + 6] = (l.color & 255) / 255;
      d[o + 7] = l.intensity;
      d[o + 8] = l.flicker ?? 0;
      d[o + 9] = l.shadows === false ? 0 : 1;
      n++;
    }
    if (n === 0) return;
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buffer);
    gl.bufferData(gl.ARRAY_BUFFER, d.subarray(0, n * FLOATS), gl.DYNAMIC_DRAW);
    this.shader
      .use()
      .vec2('u_cam', camera.relX, camera.relY)
      .vec2('u_viewport', camera.viewportWidth, camera.viewportHeight)
      .float('u_zoom', camera.zoom)
      .float('u_time', time)
      .vec2('u_infoOrigin', infoOriginX, infoOriginY)
      .float('u_infoSize', tileInfo.width)
      .float('u_tileSize', tileSize)
      .int('u_tileInfo', 0);
    tileInfo.bind(0);
    setBlend(gl, 'additive');
    gl.blendFunc(gl.ONE, gl.ONE);
    gl.bindVertexArray(this.vao);
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, n);
    gl.bindVertexArray(null);
    gpuStats.drawCalls++;
    gpuStats.instances += n;
  }
}
