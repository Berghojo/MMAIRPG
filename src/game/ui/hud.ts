import { CHUNK_MASK, CHUNK_SHIFT, type FieldOfView, type World } from '../../engine';

export interface MapDot {
  x: number;
  y: number;
  color: string;
}

/** DOM overlay: debug stats, chat log, minimap, controls. */
export class Hud {
  private readonly stats: HTMLElement;
  private readonly log: HTMLElement;
  private readonly chatInput: HTMLInputElement;
  private readonly map: HTMLCanvasElement;
  private readonly mapCtx: CanvasRenderingContext2D;
  private readonly mapImage: ImageData;
  onChat: ((text: string) => void) | null = null;
  onChatFocus: ((focused: boolean) => void) | null = null;

  constructor(root: HTMLElement) {
    root.innerHTML = `
      <div id="stats"></div>
      <canvas id="minimap" width="160" height="160"></canvas>
      <div id="chat"><div id="log"></div><input id="chat-input" maxlength="120" placeholder="Enter = chatten" /></div>
      <div id="help">WASD/Pfeile bewegen &middot; in Monster laufen = angreifen &middot; Leertaste graben/faellen &middot; T Fackel &middot;
        Mausrad Zoom &middot; L Licht &middot; F Nebel &middot; N Zeitraffer &middot; H Stats</div>`;
    this.stats = root.querySelector('#stats')!;
    this.log = root.querySelector('#log')!;
    this.chatInput = root.querySelector('#chat-input')!;
    this.map = root.querySelector('#minimap')!;
    this.mapCtx = this.map.getContext('2d')!;
    this.mapImage = this.mapCtx.createImageData(this.map.width, this.map.height);

    window.addEventListener('keydown', (e) => {
      if (e.code === 'Enter' && document.activeElement !== this.chatInput) {
        e.preventDefault();
        this.chatInput.focus();
      }
    });
    this.chatInput.addEventListener('focus', () => this.onChatFocus?.(true));
    this.chatInput.addEventListener('blur', () => this.onChatFocus?.(false));
    this.chatInput.addEventListener('keydown', (e) => {
      e.stopPropagation();
      if (e.code === 'Enter') {
        const t = this.chatInput.value.trim();
        if (t) this.onChat?.(t);
        this.chatInput.value = '';
        this.chatInput.blur();
      } else if (e.code === 'Escape') this.chatInput.blur();
    });
  }

  toggleStats(): void {
    this.stats.classList.toggle('hidden');
  }

  setStats(lines: string[]): void {
    this.stats.textContent = lines.join('\n');
  }

  addLog(text: string, cls = ''): void {
    const div = document.createElement('div');
    div.textContent = text;
    if (cls) div.className = cls;
    this.log.appendChild(div);
    while (this.log.childElementCount > 8) this.log.firstElementChild!.remove();
  }

  /** Renders explored terrain around (cx, cy), one pixel per tile. */
  drawMinimap(world: World, fov: FieldOfView, cx: number, cy: number, colors: Uint32Array, dots: MapDot[]): void {
    const w = this.map.width;
    const h = this.map.height;
    const px = new Uint32Array(this.mapImage.data.buffer);
    const x0 = cx - (w >> 1);
    const y0 = cy - (h >> 1);
    const bg = 0xff120d0b; // ABGR
    for (let y = 0; y < h; y++) {
      const wy = y0 + y;
      let chunk = null;
      let chunkCx = Number.NaN;
      for (let x = 0; x < w; x++) {
        const wx = x0 + x;
        if (wx >> CHUNK_SHIFT !== chunkCx) {
          chunkCx = wx >> CHUNK_SHIFT;
          chunk = world.peekChunk(chunkCx, wy >> CHUNK_SHIFT) ?? null;
        }
        if (!chunk) {
          px[y * w + x] = bg;
          continue;
        }
        const i = ((wy & CHUNK_MASK) << CHUNK_SHIFT) | (wx & CHUNK_MASK);
        if (!chunk.explored[i]) {
          px[y * w + x] = bg;
          continue;
        }
        const c = colors[chunk.tiles[i]];
        px[y * w + x] = fov.isVisible(wx, wy) ? c : ((c >>> 1) & 0x7f7f7f) | 0xff000000;
      }
    }
    this.mapCtx.putImageData(this.mapImage, 0, 0);
    for (const d of dots) {
      this.mapCtx.fillStyle = d.color;
      this.mapCtx.fillRect(d.x - x0 - 1, d.y - y0 - 1, 3, 3);
    }
  }
}
