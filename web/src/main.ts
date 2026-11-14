import { Engine } from './engine';
import { Game, seedFromUrl } from './game/game';
import './style.css';

function boot(): void {
  const canvas = document.querySelector<HTMLCanvasElement>('#view')!;
  const hud = document.querySelector<HTMLElement>('#hud')!;
  try {
    const engine = new Engine(canvas);
    const params = new URLSearchParams(location.search);
    const name = params.get('name') ?? `Held${Math.floor(Math.random() * 900 + 100)}`;
    const game = new Game(engine, hud, seedFromUrl(), name);
    engine.start({
      update: (dt) => game.update(dt),
      render: (_alpha, frameDt) => game.render(frameDt),
    });
    (window as unknown as { game: Game }).game = game;
  } catch (err) {
    hud.innerHTML = `<pre class="fatal">${String(err instanceof Error ? err.message : err)}</pre>`;
    throw err;
  }
}

boot();
