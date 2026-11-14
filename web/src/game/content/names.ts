import type { Rng } from '../../engine';

const START = ['Ka', 'Mor', 'El', 'Thra', 'Vy', 'Ash', 'Bri', 'Dun', 'Fen', 'Gal', 'Ily', 'Jor', 'Lu', 'Ny', 'Ro', 'Syl', 'Tor', 'Ul', 'Wen', 'Zar'];
const MID = ['', '', 'a', 'e', 'i', 'o', 'ra', 'le', 'na', 'ri', 'tho'];
const END = ['th', 'n', 'ra', 'wyn', 'dor', 'lis', 'mir', 'gar', 'ia', 'ek', 'os', 'ryn'];

/** Procedural fantasy names, e.g. "Morathdor". */
export function randomName(rng: Rng): string {
  return rng.pick(START) + rng.pick(MID) + rng.pick(END);
}

export const CHAT_LINES = [
  'Hat jemand die Kristallhoehlen gesehen?',
  'LFG Ruinen im Norden!',
  'Vorsicht, Schleime im Wald.',
  'Gute Nacht zusammen :)',
  'Wer verkauft Fackeln?',
  'Die Lava im Gebirge ist echt heiss.',
  'gg',
  'Hallo!',
  'Folgt mir, ich kenne einen Weg.',
  'Hat jemand Heiltraenke?',
];
