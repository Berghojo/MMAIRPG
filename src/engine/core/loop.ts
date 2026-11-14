export interface LoopCallbacks {
  /** Fixed-timestep simulation update. */
  update(dt: number): void;
  /** Called once per display frame. `alpha` = progress towards the next fixed step. */
  render(alpha: number, frameDt: number): void;
}

/** requestAnimationFrame loop with a fixed-step accumulator. */
export class GameLoop {
  readonly step: number;
  fps = 0;
  frameMs = 0;
  private acc = 0;
  private last = 0;
  private raf = 0;
  private running = false;
  private fpsTime = 0;
  private fpsFrames = 0;

  constructor(
    private readonly cb: LoopCallbacks,
    hz = 60,
  ) {
    this.step = 1 / hz;
  }

  start(): void {
    if (this.running) return;
    this.running = true;
    this.last = performance.now();
    this.raf = requestAnimationFrame(this.frame);
  }

  stop(): void {
    this.running = false;
    cancelAnimationFrame(this.raf);
  }

  private frame = (now: number): void => {
    if (!this.running) return;
    let dt = (now - this.last) / 1000;
    this.last = now;
    if (dt > 0.25) dt = 0.25;
    this.acc += dt;
    let steps = 0;
    while (this.acc >= this.step && steps < 8) {
      this.cb.update(this.step);
      this.acc -= this.step;
      steps++;
    }
    const t0 = performance.now();
    this.cb.render(this.acc / this.step, dt);
    this.frameMs = performance.now() - t0;

    this.fpsTime += dt;
    this.fpsFrames++;
    if (this.fpsTime >= 0.5) {
      this.fps = Math.round(this.fpsFrames / this.fpsTime);
      this.fpsTime = 0;
      this.fpsFrames = 0;
    }
    this.raf = requestAnimationFrame(this.frame);
  };
}
