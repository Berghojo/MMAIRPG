const PREVENT_DEFAULT = new Set([
  'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space', 'Tab',
]);

/** Keyboard + mouse state. Codes are KeyboardEvent.code values ("KeyW", "ArrowUp", ...). */
export class Input {
  mouseX = 0;
  mouseY = 0;
  /** Set to false while a text field (e.g. chat) has focus. */
  enabled = true;
  private readonly down = new Set<string>();
  private readonly pressed = new Set<string>();
  private wheel = 0;
  private clicks = 0;

  constructor(target: HTMLElement) {
    window.addEventListener('keydown', (e) => {
      if (!this.enabled) return;
      if (!e.repeat) this.pressed.add(e.code);
      this.down.add(e.code);
      if (PREVENT_DEFAULT.has(e.code)) e.preventDefault();
    });
    window.addEventListener('keyup', (e) => this.down.delete(e.code));
    window.addEventListener('blur', () => this.down.clear());
    target.addEventListener('mousemove', (e) => {
      this.mouseX = e.offsetX;
      this.mouseY = e.offsetY;
    });
    target.addEventListener('mousedown', () => this.clicks++);
    target.addEventListener(
      'wheel',
      (e) => {
        e.preventDefault();
        this.wheel += Math.sign(e.deltaY);
      },
      { passive: false },
    );
  }

  isDown(...codes: string[]): boolean {
    if (!this.enabled) return false;
    for (const c of codes) if (this.down.has(c)) return true;
    return false;
  }

  wasPressed(...codes: string[]): boolean {
    for (const c of codes) if (this.pressed.has(c)) return true;
    return false;
  }

  consumeWheel(): number {
    const w = this.wheel;
    this.wheel = 0;
    return w;
  }

  consumeClick(): boolean {
    const c = this.clicks > 0;
    this.clicks = 0;
    return c;
  }

  /** Clears the per-frame "pressed" state. Call after the update that consumed it. */
  endFrame(): void {
    this.pressed.clear();
  }
}
