# Asset Pipeline Specification (glTF 2.0 PBR)

All character bodies, modular armor, hair, weapons, props, and environments are authored externally (Blender, Substance Painter, or customized CC0/kitbashed assets) and exported to **binary glTF 2.0 (`.glb`)**. No runtime procedural mesh sculpting or procedural map generation is used.

## 1. Coordinate System & Units

- **Units:** 1 unit = 1 metre.
- **Axes:** Right-handed Y-up (`+Y` up, `+Z` forward, `+X` character's left).
- **Geometry:** Indexed triangle lists, CCW front-facing winding.
- **Tangents:** MikkTSpace `TANGENT` (`VEC4` with bitangent sign in `w`). If omitted in `.glb`, the engine computes per-vertex UV tangents on load.
- **Character Bind Pose:** Standing A-pose with feet at `Y = 0`, facing `+Z`, arms angled ~24 deg (`0.42 rad`) outward from vertical.

## 2. Canonical Skeleton (`HumanoidRig`)

Core bone indices `0..18` are fixed for animation compatibility. Extended bones (`19+`) are optional; if present in a `.glb` skin they animate automatically or inherit their parent bind transform.

| Index | Canonical Name | Accepted Aliases | Parent |
|------:|----------------|------------------|--------|
| 0 | `pelvis` | `hips`, `root` | - |
| 1 | `spine` | `spine1`, `spine_01` | `pelvis` |
| 2 | `chest` | `spine2`, `spine_02`, `upper_chest` | `spine` |
| 3 | `neck` | `neck_01` | `chest` |
| 4 | `head` | `head_01` | `neck` |
| 5 | `shoulder_l` | `clavicle_l`, `shoulder.l` | `chest` |
| 6 | `upperarm_l` | `upper_arm_l`, `upperarm.l` | `shoulder_l` |
| 7 | `forearm_l` | `lower_arm_l`, `forearm.l` | `upperarm_l` |
| 8 | `hand_l` | `wrist_l`, `hand.l` | `forearm_l` |
| 9 | `thigh_l` | `upperleg_l`, `thigh.l` | `pelvis` |
| 10 | `shin_l` | `calf_l`, `lowerleg_l`, `shin.l` | `thigh_l` |
| 11 | `foot_l` | `ankle_l`, `foot.l` | `shin_l` |
| 12 | `shoulder_r` | `clavicle_r`, `shoulder.r` | `chest` |
| 13 | `upperarm_r` | `upper_arm_r`, `upperarm.r` | `shoulder_r` |
| 14 | `forearm_r` | `lower_arm_r`, `forearm.r` | `upperarm_r` |
| 15 | `hand_r` | `wrist_r`, `hand.r` | `forearm_r` |
| 16 | `thigh_r` | `upperleg_r`, `thigh.r` | `pelvis` |
| 17 | `shin_r` | `calf_r`, `lowerleg_r`, `shin.r` | `thigh_r` |
| 18 | `foot_r` | `ankle_r`, `foot.r` | `shin_r` |

Optional extended bones (`19+`):
- Face: `jaw`, `eye_l`, `eye_r`
- Hands/Twists: `forearm_twist_l`, `forearm_twist_r`, `thumb_l`, `index_l`, `mid_l`, `thumb_r`, `index_r`, `mid_r`
- Cloth/Hair: `coat_front`, `coat_back`, `coat_l`, `coat_r`, `hair_back`

## 3. Character & Modular Armor Directory Layout

- **Master Base Bodies:**
  - `assets/models/bodies/human_m.glb`
  - `assets/models/bodies/human_f.glb`
  - Primitives/nodes must be tagged with `extras.bodyRegion` (or node/material name keyword) from:
    `scalp`, `torso`, `upper_arms`, `forearms`, `hands`, `thighs`, `shins`, `feet` (untagged = always visible, e.g. face/eyes).
- **Modular Armor Pieces** (gender-specific and class-locked):
  - `assets/models/armor/<class>/<slot>/<item_id>_m.glb`
  - `assets/models/armor/<class>/<slot>/<item_id>_f.glb`
  - `<class>`: `schuetze`, `bollwerk`, `feldscher`, `klinge`
  - `<slot>`: `head`, `shoulders`, `torso`, `legs`, `boots`, `back`
- **Hair:** `assets/models/hair/<style>.glb` (alpha-masked layered cards, `shadingModel: "hair"`, `doubleSided: true`).
- **Weapons:** `assets/models/weapons/<weapon_id>.glb` (origin at grip center, blade/barrel along `+Y` or `+Z` per socket convention).

## 4. PBR Texture & Material Contract

Standard glTF 2.0 `pbrMetallicRoughness` materials using embedded PNGs (or external PNG / BC7/BC5 `.dds` sidecars):

| Slot | Texture | Color Space | Channel Packing |
|------|---------|-------------|-----------------|
| Albedo / Cutout | `baseColorTexture` | sRGB | `RGB` = Albedo, `A` = Opacity (for `MASK`/`BLEND`) |
| Normal | `normalTexture` | Linear | Tangent-space OpenGL (`+Y` up) |
| ORM | `occlusionTexture` / `metallicRoughnessTexture` | Linear | `R` = AO, `G` = Roughness, `B` = Metallic |
| Emissive | `emissiveTexture` | sRGB | Self-illumination HDR scaled by `emissiveFactor` |
| Dye Mask (optional) | `extras.dyeMaskTexture` (or material/image name containing `dyemask`) | Linear | `RGBA` = 4 independent recolor channel weights (`R`=0, `G`=1, `B`=2, `A`=3) |

Optional material `extras`:
- `shadingModel`: `"standard"` (default), `"skin"`, `"hair"`
- `hideBodyMask`: integer bitmask or array of region names (`["torso", "upper_arms"]`)

## 5. Authored Map Package Format

Each map lives in `assets/maps/<map_id>/scene.json`:
- Lighting & atmosphere (`isUnderground`, `skyboxTexture`, `sunDir`, `sunColor`, `ambientTint`, `groundBounce`, `fogDensity`, `fogTint`, `wetness`, `haze`, `exposure`)
- `meshes`: array of relative `.glb` paths (`assets/models/env/...`)
- `instances`: `{ "mesh": idx, "pos": [x,y,z], "rot": [rx,ry,rz], "scale": [sx,sy,sz], "lodDist": m, "maxDist": m, "castsShadow": bool, "collider": bool }`
- `collisionMesh`: dedicated `.glb` (or built from `collider: true` instances)
- `navmeshFile`: optional `navmesh.bin` (otherwise baked from walkable collision faces)
- `lights`, `steamVents`, `waterPlanes`, `reflectionProbes`, `elevators`, `spawn`, `npcPois`, `hostileSpawns`

Use `tools/blender_export_character.py` and `tools/blender_export_map.py` to export directly from Blender 4.x.
