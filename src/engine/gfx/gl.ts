export type GL = WebGL2RenderingContext;

/** Per-frame GPU counters, shown in the debug HUD. */
export const gpuStats = {
  drawCalls: 0,
  instances: 0,
  reset(): void {
    this.drawCalls = 0;
    this.instances = 0;
  },
};

export function createContext(canvas: HTMLCanvasElement): GL {
  const gl = canvas.getContext('webgl2', {
    alpha: false,
    antialias: false,
    depth: false,
    stencil: false,
    premultipliedAlpha: false,
    preserveDrawingBuffer: false,
    powerPreference: 'high-performance',
  });
  if (!gl) throw new Error('WebGL2 wird von diesem Browser nicht unterstuetzt.');
  gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
  gl.disable(gl.DEPTH_TEST);
  gl.disable(gl.CULL_FACE);
  return gl;
}

/**
 * Shared unit quad (0..1) drawn as a 4-vertex triangle strip. Every instanced
 * renderer binds it as attribute location 0.
 */
export function createUnitQuad(gl: GL): WebGLBuffer {
  const buf = gl.createBuffer()!;
  gl.bindBuffer(gl.ARRAY_BUFFER, buf);
  gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([0, 0, 1, 0, 0, 1, 1, 1]), gl.STATIC_DRAW);
  return buf;
}

export function bindUnitQuad(gl: GL, quad: WebGLBuffer): void {
  gl.bindBuffer(gl.ARRAY_BUFFER, quad);
  gl.enableVertexAttribArray(0);
  gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 8, 0);
  gl.vertexAttribDivisor(0, 0);
}

export type BlendMode = 'none' | 'alpha' | 'additive';

export function setBlend(gl: GL, mode: BlendMode): void {
  if (mode === 'none') {
    gl.disable(gl.BLEND);
    return;
  }
  gl.enable(gl.BLEND);
  if (mode === 'alpha') gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  else gl.blendFunc(gl.SRC_ALPHA, gl.ONE);
}
