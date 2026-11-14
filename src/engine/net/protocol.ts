/**
 * Wire protocol between client and (authoritative) server.
 * The world itself is never sent: both sides generate it from the seed,
 * only tile diffs and entity states travel over the network.
 */
export type EntityKind = 'player' | 'monster';

export interface EntityState {
  id: number;
  kind: EntityKind;
  /** Atlas sprite name. */
  sprite: string;
  /** Position in tiles (fractional while moving). */
  x: number;
  y: number;
  name: string;
  hp: number;
  maxHp: number;
  /** Packed RGBA tint (u32). */
  tint: number;
  /** -1 = facing left, 1 = right. */
  facing: number;
}

export interface Snapshot {
  tick: number;
  /** Server time in seconds. */
  time: number;
  entities: EntityState[];
}

export interface TileDiff {
  x: number;
  y: number;
  tile: number;
}

export type ServerMessage =
  | { type: 'welcome'; playerId: number; seed: number; spawnX: number; spawnY: number; time: number; tiles: TileDiff[] }
  | { type: 'snapshot'; snapshot: Snapshot }
  | { type: 'tiles'; tiles: TileDiff[] }
  | { type: 'hit'; targetId: number; sourceId: number; amount: number; killed: boolean }
  | { type: 'chat'; fromId: number; name: string; text: string }
  | { type: 'respawn'; x: number; y: number };

export type ClientMessage =
  | { type: 'hello'; name: string }
  | { type: 'move'; x: number; y: number; facing: number }
  | { type: 'setTile'; x: number; y: number; tile: number }
  | { type: 'attack'; targetId: number }
  | { type: 'chat'; text: string };

/** Transport abstraction: a WebSocket implementation can replace the in-process one. */
export interface Connection {
  send(msg: ClientMessage): void;
  /** Returns and clears all messages received so far. */
  poll(): ServerMessage[];
}
