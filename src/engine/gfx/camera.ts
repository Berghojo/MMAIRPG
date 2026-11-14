import { clamp } from '../core/math';

/**
 * 2D camera with camera-relative rendering.
 *
 * World coordinates are doubles (pixels, 16 per tile) and can grow very large in an
 * endless MMO world. GPU floats are only 32 bit, so everything is uploaded relative to a
 * coarse "render origin" close to the camera. That keeps precision exact at any distance.
 */
export class Camera2D {
  /** Camera centre in world pixels. */
  x = 0;
  y = 0;
  /** Device pixels per world pixel. Integer zoom keeps pixel art crisp. */
  zoom = 3;
  minZoom = 1;
  maxZoom = 10;
  viewportWidth = 1;
  viewportHeight = 1;

  /** Pixel-snapped centre actually used for rendering. */
  renderX = 0;
  renderY = 0;
  /** Render origin (world px); all GPU positions are relative to it. */
  originX = 0;
  originY = 0;

  private static readonly ORIGIN_GRID = 4096;

  setZoom(z: number): void {
    this.zoom = clamp(Math.round(z), this.minZoom, this.maxZoom);
  }

  /** Call once per frame before rendering. */
  prepare(viewportWidth: number, viewportHeight: number): void {
    this.viewportWidth = viewportWidth;
    this.viewportHeight = viewportHeight;
    this.renderX = Math.round(this.x * this.zoom) / this.zoom;
    this.renderY = Math.round(this.y * this.zoom) / this.zoom;
    this.originX = Math.floor(this.renderX / Camera2D.ORIGIN_GRID) * Camera2D.ORIGIN_GRID;
    this.originY = Math.floor(this.renderY / Camera2D.ORIGIN_GRID) * Camera2D.ORIGIN_GRID;
  }

  /** Camera centre relative to the render origin (what shaders receive as u_cam). */
  get relX(): number {
    return this.renderX - this.originX;
  }
  get relY(): number {
    return this.renderY - this.originY;
  }

  get worldWidth(): number {
    return this.viewportWidth / this.zoom;
  }
  get worldHeight(): number {
    return this.viewportHeight / this.zoom;
  }

  /** Device pixel -> world pixel. */
  screenToWorld(px: number, py: number): { x: number; y: number } {
    return {
      x: this.renderX + (px - this.viewportWidth / 2) / this.zoom,
      y: this.renderY + (py - this.viewportHeight / 2) / this.zoom,
    };
  }

  worldToScreen(wx: number, wy: number): { x: number; y: number } {
    return {
      x: (wx - this.renderX) * this.zoom + this.viewportWidth / 2,
      y: (wy - this.renderY) * this.zoom + this.viewportHeight / 2,
    };
  }

  /** Visible world rectangle, expanded by `margin` world px. */
  bounds(margin = 0): { x0: number; y0: number; x1: number; y1: number } {
    const hw = this.worldWidth / 2 + margin;
    const hh = this.worldHeight / 2 + margin;
    return { x0: this.renderX - hw, y0: this.renderY - hh, x1: this.renderX + hw, y1: this.renderY + hh };
  }
}
