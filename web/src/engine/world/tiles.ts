export interface TileLight {
  /** 0xRRGGBB */
  color: number;
  /** Radius in tiles. */
  radius: number;
  intensity: number;
  /** 0 = steady, 1 = torch-like flicker. */
  flicker?: number;
}

export interface TileDefInput {
  name: string;
  /** Atlas sprite name. Its cells are variants, or animation frames if `animated`. */
  sprite: string;
  solid?: boolean;
  /** Blocks line of sight (field of view). */
  opaque?: boolean;
  /** Blocks light (casts shadows). Defaults to `opaque`. */
  shadow?: boolean;
  animated?: boolean;
  /** Sprite drawn instead of `sprite` when the tile below is not a wall (3/4 "front face"). */
  face?: string;
  /** Tile drawn underneath (for sprites with transparency). 'auto' = copy a walkable neighbour. */
  under?: string;
  /** Random per-tile brightness variation (0..1). */
  jitter?: number;
  liquid?: boolean;
  light?: TileLight;
  /** Minimap colour 0xRRGGBB. */
  mapColor: number;
}

export interface TileDef extends TileDefInput {
  id: number;
  solid: boolean;
  opaque: boolean;
  shadow: boolean;
}

/** Up to 256 tile types (chunks store tiles as bytes). */
export class TileRegistry {
  readonly defs: TileDef[] = [];
  readonly solidTable = new Uint8Array(256);
  readonly opaqueTable = new Uint8Array(256);
  readonly shadowTable = new Uint8Array(256);
  private readonly byName = new Map<string, TileDef>();
  /** Fallback ground for `under: 'auto'` tiles. */
  defaultGround = 0;

  register(input: TileDefInput): number {
    const id = this.defs.length;
    if (id > 255) throw new Error('Maximal 256 Tile-Typen');
    if (this.byName.has(input.name)) throw new Error(`Tile "${input.name}" existiert bereits`);
    const opaque = input.opaque ?? false;
    const def: TileDef = { ...input, id, solid: input.solid ?? false, opaque, shadow: input.shadow ?? opaque };
    this.defs.push(def);
    this.byName.set(def.name, def);
    this.solidTable[id] = def.solid ? 1 : 0;
    this.opaqueTable[id] = def.opaque ? 1 : 0;
    this.shadowTable[id] = def.shadow ? 1 : 0;
    return id;
  }

  get(id: number): TileDef {
    return this.defs[id] ?? this.defs[0];
  }

  id(name: string): number {
    const d = this.byName.get(name);
    if (!d) throw new Error(`Unbekanntes Tile "${name}"`);
    return d.id;
  }
}
