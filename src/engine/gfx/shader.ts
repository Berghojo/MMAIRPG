import type { GL } from './gl';

function compile(gl: GL, type: number, src: string, name: string): WebGLShader {
  const sh = gl.createShader(type)!;
  gl.shaderSource(sh, src);
  gl.compileShader(sh);
  if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
    const log = gl.getShaderInfoLog(sh) ?? '';
    const numbered = src
      .split('\n')
      .map((l, i) => `${String(i + 1).padStart(3)}: ${l}`)
      .join('\n');
    gl.deleteShader(sh);
    throw new Error(`Shader "${name}" (${type === gl.VERTEX_SHADER ? 'vertex' : 'fragment'}) kompiliert nicht:\n${log}\n${numbered}`);
  }
  return sh;
}

/** Linked GLSL ES 3.00 program with a uniform location cache. */
export class Shader {
  readonly program: WebGLProgram;
  private readonly locations = new Map<string, WebGLUniformLocation | null>();

  constructor(
    private readonly gl: GL,
    vertexSrc: string,
    fragmentSrc: string,
    readonly name = 'shader',
  ) {
    const vs = compile(gl, gl.VERTEX_SHADER, vertexSrc, name);
    const fs = compile(gl, gl.FRAGMENT_SHADER, fragmentSrc, name);
    const p = gl.createProgram()!;
    gl.attachShader(p, vs);
    gl.attachShader(p, fs);
    gl.linkProgram(p);
    gl.deleteShader(vs);
    gl.deleteShader(fs);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) {
      throw new Error(`Shader "${name}" linkt nicht: ${gl.getProgramInfoLog(p)}`);
    }
    this.program = p;
  }

  use(): this {
    this.gl.useProgram(this.program);
    return this;
  }

  private loc(name: string): WebGLUniformLocation | null {
    let l = this.locations.get(name);
    if (l === undefined) {
      l = this.gl.getUniformLocation(this.program, name);
      this.locations.set(name, l);
    }
    return l;
  }

  int(name: string, v: number): this {
    this.gl.uniform1i(this.loc(name), v);
    return this;
  }
  float(name: string, v: number): this {
    this.gl.uniform1f(this.loc(name), v);
    return this;
  }
  vec2(name: string, x: number, y: number): this {
    this.gl.uniform2f(this.loc(name), x, y);
    return this;
  }
  vec3(name: string, x: number, y: number, z: number): this {
    this.gl.uniform3f(this.loc(name), x, y, z);
    return this;
  }
  vec4(name: string, x: number, y: number, z: number, w: number): this {
    this.gl.uniform4f(this.loc(name), x, y, z, w);
    return this;
  }

  dispose(): void {
    this.gl.deleteProgram(this.program);
  }
}

/** GLSL snippet shared by all world-space shaders: world (render-origin relative) -> clip space. */
export const GLSL_VIEW = /* glsl */ `
uniform vec2 u_cam;       // camera centre, relative to the render origin (world px)
uniform vec2 u_viewport;  // target size in device px
uniform float u_zoom;     // device px per world px
vec4 worldToClip(vec2 world) {
  vec2 s = (world - u_cam) * u_zoom / (u_viewport * 0.5);
  return vec4(s.x, -s.y, 0.0, 1.0);
}
`;
