import type { Camera2D } from './camera';
import { bindUnitQuad, gpuStats, setBlend, type BlendMode, type GL } from './gl';
import { GLSL_VIEW, Shader } from './shader';
import type { Texture } from './texture';
import type { UvRect } from './atlas';

const VS = /* glsl */ `#version 300 es
precision highp float;
layout(location = 0) in vec2 a_corner;
layout(location = 1) in vec4 i_posSize;   // centre xy, size wh (world px, origin relative)
layout(location = 2) in vec4 i_uv;        // u0 v0 u1 v1
layout(location = 3) in float i_rot;
layout(location = 4) in vec4 i_color;
${GLSL_VIEW}
out vec2 v_uv;
out vec4 v_color;
void main() {
  vec2 local = (a_corner - 0.5) * i_posSize.zw;
  float c = cos(i_rot), s = sin(i_rot);
  local = vec2(local.x * c - local.y * s, local.x * s + local.y * c);
  gl_Position = worldToClip(i_posSize.xy + local);
  v_uv = mix(i_uv.xy, i_uv.zw, a_corner);
  v_color = i_color;
}`;

const FS = /* glsl */ `#version 300 es
precision mediump float;
uniform sampler2D u_tex;
in vec2 v_uv;
in vec4 v_color;
out vec4 o_color;
void main() {
  vec4 c = texture(u_tex, v_uv) * v_color;
  if (c.a < 0.004) discard;
  o_color = c;
}`;

const FLOATS = 10; // posSize(4) uv(4) rot(1) color(1 packed u32)

/**
 * Instanced sprite batch: one draw call per texture/blend-mode run, up to `capacity`
 * sprites each. Positions are world pixels; the batch subtracts the camera's render origin.
 */
export class SpriteBatch {
  private readonly shader: Shader;
  private readonly vao: WebGLVertexArrayObject;
  private readonly buffer: WebGLBuffer;
  private readonly f32: Float32Array;
  private readonly u32: Uint32Array;
  private count = 0;
  private texture: Texture | null = null;
  private blend: BlendMode = 'alpha';
  private camera: Camera2D | null = null;
  /** Snap unrotated sprites to whole device pixels (crisp pixel art). */
  pixelSnap = true;

  constructor(
    private readonly gl: GL,
    quad: WebGLBuffer,
    readonly capacity = 16384,
  ) {
    this.shader = new Shader(gl, VS, FS, 'sprite');
    const bytes = new ArrayBuffer(capacity * FLOATS * 4);
    this.f32 = new Float32Array(bytes);
    this.u32 = new Uint32Array(bytes);

    this.vao = gl.createVertexArray()!;
    gl.bindVertexArray(this.vao);
    bindUnitQuad(gl, quad);
    this.buffer = gl.createBuffer()!;
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buffer);
    gl.bufferData(gl.ARRAY_BUFFER, bytes.byteLength, gl.DYNAMIC_DRAW);
    const stride = FLOATS * 4;
    const attr = (loc: number, size: number, type: number, norm: boolean, offset: number) => {
      gl.enableVertexAttribArray(loc);
      gl.vertexAttribPointer(loc, size, type, norm, stride, offset);
      gl.vertexAttribDivisor(loc, 1);
    };
    attr(1, 4, gl.FLOAT, false, 0);
    attr(2, 4, gl.FLOAT, false, 16);
    attr(3, 1, gl.FLOAT, false, 32);
    attr(4, 4, gl.UNSIGNED_BYTE, true, 36);
    gl.bindVertexArray(null);
  }

  begin(camera: Camera2D): void {
    this.camera = camera;
    this.count = 0;
    this.texture = null;
    this.blend = 'alpha';
  }

  setBlend(mode: BlendMode): void {
    if (mode !== this.blend) {
      this.flush();
      this.blend = mode;
    }
  }

  /**
   * Queue a sprite. (cx, cy) is the centre in world px.
   * Pass a negative width to mirror horizontally.
   */
  draw(tex: Texture, cx: number, cy: number, w: number, h: number, uv: UvRect, color = 0xffffffff, rotation = 0): void {
    if (tex !== this.texture) {
      this.flush();
      this.texture = tex;
    }
    if (this.count >= this.capacity) this.flush();
    const cam = this.camera!;
    let x = cx - cam.originX;
    let y = cy - cam.originY;
    if (this.pixelSnap && rotation === 0) {
      const z = cam.zoom;
      x = Math.round(x * z) / z;
      y = Math.round(y * z) / z;
    }
    const o = this.count * FLOATS;
    const f = this.f32;
    f[o] = x;
    f[o + 1] = y;
    f[o + 2] = w;
    f[o + 3] = h;
    f[o + 4] = uv[0];
    f[o + 5] = uv[1];
    f[o + 6] = uv[2];
    f[o + 7] = uv[3];
    f[o + 8] = rotation;
    this.u32[o + 9] = color;
    this.count++;
  }

  flush(): void {
    if (this.count === 0 || !this.texture || !this.camera) {
      this.count = 0;
      return;
    }
    const gl = this.gl;
    const cam = this.camera;
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buffer);
    gl.bufferSubData(gl.ARRAY_BUFFER, 0, this.f32, 0, this.count * FLOATS);
    this.shader
      .use()
      .vec2('u_cam', cam.relX, cam.relY)
      .vec2('u_viewport', cam.viewportWidth, cam.viewportHeight)
      .float('u_zoom', cam.zoom)
      .int('u_tex', 0);
    this.texture.bind(0);
    setBlend(gl, this.blend);
    gl.bindVertexArray(this.vao);
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, this.count);
    gl.bindVertexArray(null);
    gpuStats.drawCalls++;
    gpuStats.instances += this.count;
    this.count = 0;
  }

  end(): void {
    this.flush();
  }
}
