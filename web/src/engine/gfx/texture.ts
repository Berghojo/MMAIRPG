import type { GL } from './gl';

export type TextureFormat = 'rgba8' | 'rg8' | 'r8';

export interface TextureOptions {
  filter?: 'nearest' | 'linear';
  wrap?: 'clamp' | 'repeat';
  format?: TextureFormat;
}

function formatInfo(gl: GL, f: TextureFormat): [number, number] {
  switch (f) {
    case 'rg8':
      return [gl.RG8, gl.RG];
    case 'r8':
      return [gl.R8, gl.RED];
    default:
      return [gl.RGBA8, gl.RGBA];
  }
}

export class Texture {
  readonly handle: WebGLTexture;
  width: number;
  height: number;
  private readonly internalFormat: number;
  private readonly format: number;

  constructor(
    private readonly gl: GL,
    width: number,
    height: number,
    opts: TextureOptions = {},
    data: ArrayBufferView | null = null,
  ) {
    this.width = width;
    this.height = height;
    [this.internalFormat, this.format] = formatInfo(gl, opts.format ?? 'rgba8');
    this.handle = gl.createTexture()!;
    gl.bindTexture(gl.TEXTURE_2D, this.handle);
    const filter = opts.filter === 'linear' ? gl.LINEAR : gl.NEAREST;
    const wrap = opts.wrap === 'repeat' ? gl.REPEAT : gl.CLAMP_TO_EDGE;
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, filter);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filter);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wrap);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, wrap);
    this.allocate(data);
  }

  static fromSource(gl: GL, source: TexImageSource, width: number, height: number, opts: TextureOptions = {}): Texture {
    const t = new Texture(gl, width, height, opts);
    gl.bindTexture(gl.TEXTURE_2D, t.handle);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, source);
    return t;
  }

  private allocate(data: ArrayBufferView | null): void {
    const gl = this.gl;
    gl.texImage2D(gl.TEXTURE_2D, 0, this.internalFormat, this.width, this.height, 0, this.format, gl.UNSIGNED_BYTE, data);
  }

  /** Replace the full image (same size). */
  upload(data: ArrayBufferView): void {
    const gl = this.gl;
    gl.bindTexture(gl.TEXTURE_2D, this.handle);
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, this.width, this.height, this.format, gl.UNSIGNED_BYTE, data);
  }

  resize(width: number, height: number): void {
    if (width === this.width && height === this.height) return;
    this.width = width;
    this.height = height;
    this.gl.bindTexture(this.gl.TEXTURE_2D, this.handle);
    this.allocate(null);
  }

  bind(unit: number): void {
    this.gl.activeTexture(this.gl.TEXTURE0 + unit);
    this.gl.bindTexture(this.gl.TEXTURE_2D, this.handle);
  }

  dispose(): void {
    this.gl.deleteTexture(this.handle);
  }
}

/** Offscreen colour target (framebuffer + texture). */
export class RenderTarget {
  readonly texture: Texture;
  readonly fbo: WebGLFramebuffer;

  constructor(
    private readonly gl: GL,
    width: number,
    height: number,
    filter: 'nearest' | 'linear' = 'linear',
  ) {
    this.texture = new Texture(gl, width, height, { filter, wrap: 'clamp' });
    this.fbo = gl.createFramebuffer()!;
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.fbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, this.texture.handle, 0);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }

  get width(): number {
    return this.texture.width;
  }
  get height(): number {
    return this.texture.height;
  }

  resize(width: number, height: number): void {
    this.texture.resize(Math.max(1, width), Math.max(1, height));
  }

  bind(): void {
    this.gl.bindFramebuffer(this.gl.FRAMEBUFFER, this.fbo);
    this.gl.viewport(0, 0, this.width, this.height);
  }
}
