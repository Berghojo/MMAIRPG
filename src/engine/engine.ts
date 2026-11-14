import { GameLoop, type LoopCallbacks } from './core/loop';
import { Input } from './core/input';
import { Camera2D } from './gfx/camera';
import { createContext, type GL } from './gfx/gl';

/** Owns the canvas, GL context, input, camera and main loop. */
export class Engine {
  readonly gl: GL;
  readonly input: Input;
  readonly camera = new Camera2D();
  /** Zoom in CSS pixels per world pixel; converted to device pixels on resize. */
  cssZoom = 3;
  private loop: GameLoop | null = null;

  constructor(readonly canvas: HTMLCanvasElement) {
    this.gl = createContext(canvas);
    this.input = new Input(canvas);
    window.addEventListener('resize', () => this.resize());
    this.resize();
  }

  get dpr(): number {
    return Math.min(window.devicePixelRatio || 1, 3);
  }

  get fps(): number {
    return this.loop?.fps ?? 0;
  }

  get frameMs(): number {
    return this.loop?.frameMs ?? 0;
  }

  resize(): void {
    const dpr = this.dpr;
    // Even sizes keep the screen centre on a pixel boundary -> crisp pixel art.
    const w = Math.max(2, Math.floor((this.canvas.clientWidth * dpr) / 2) * 2);
    const h = Math.max(2, Math.floor((this.canvas.clientHeight * dpr) / 2) * 2);
    if (this.canvas.width !== w || this.canvas.height !== h) {
      this.canvas.width = w;
      this.canvas.height = h;
    }
    // Keep the visible area within the renderer's 192-tile info window.
    this.camera.minZoom = Math.max(1, Math.ceil(Math.max(w, h) / (16 * 140)));
    this.applyZoom();
  }

  applyZoom(): void {
    this.camera.setZoom(this.cssZoom * this.dpr);
  }

  /** Device pixel coordinates of the mouse. */
  mouseDevice(): { x: number; y: number } {
    return { x: this.input.mouseX * this.dpr, y: this.input.mouseY * this.dpr };
  }

  start(cb: LoopCallbacks): void {
    this.loop = new GameLoop(cb, 60);
    this.loop.start();
  }
}
