# Carved heads

Target: `docs/concept/koepfe_frauen.png` and `koepfe_maenner.png`. Every head, hairstyle and beard is a fixed model, written in millimetres from the nose tip
(x outward, y up, z forward). Brows of pale-haired women are painted in a fixed taupe (`FrontPaint.brow_tone`) instead of the hair colour.

- `../mm_clay.py`: the clay (add, cut, soften, locks, braids) and its casting into a mesh
- `carve_kit.py`: block, nose, eye, lips, ear; `front_paint.py`: the painted face as seen from the front
- `carved.py` (human, elf), `carved_dwarves.py`, `carved_ratfolk.py`, `carved_automatons.py`, `carved_styles.py` (more hair and beards)
- `borrowed_heads.py`: the six human, elf and dwarf heads, built from the two CC0 heads in `sources/`. Eyes, nose, mouth and chin stay where
  their sculptor put them; a `Look` per head scales the face as a whole, widens it for dwarves, fits the skull under our hair and takes the ears
  off the elves. Women get `soften_features` (slim nose, full lips, smooth brow, larger eyes) and `smoothed` rounds the creases at the nose wings,
  under the eyes and the lower lip. `without_mouth_inside` drops the source's mouth cavity: the chin before it is too thin for the clay.
- `elf_circlet_hair.py`: the elf woman's long waved hair with a silver circlet (METAL) and its stone (GLOW). The band is laid onto the hair and
  the brow (`front_of`) and sinks into the hair at the sides.
- `heads.py`: the list of all heads and hairstyles and the writer of the `.mmh` files
- `carved_faces.py`: the 24 further faces `{human,elf,dwarf,rat}_{m,f}_{a,b,c}` (targets `docs/concept/gesichter_*.png`). Each is a base head plus a
  table of measurements (jaw, chin, cheekbones, nose, eyes, lips, ears, rat muzzle and ruff) that moves the finished points, and extra strokes on the
  base painting. Hats, hair and beards are shared: keep the skull above the brows as it is and male jaws within a few millimetres of the base,
  or `beard_trimmed` no longer covers them.
- `civil.py` (registry), `civil_kit.py` (waves, curls, braids, brass cuffs, the hat envelope), `civil_hair_{h,e,d}.py`, `civil_manes.py`,
  `civil_beards.py`, `civil_automatons.py`: the civilians of docs/ZIVILKLEIDUNG.md after `docs/concept/frisuren_*.png`. Every hairstyle
  also builds `<name>_hat`: above the line y = 68 + 0.22 (z + 100) it lies within 4.5 mm of the skull, the lengths stay.

```
python -I tools/blender/heads/heads.py                 # everything, about ten minutes; or single names, `paint` for the faces
mm_texbake --rgba assets/models/heads/head_paint.rgba --dds assets/models/heads/head_paint.dds && rm assets/models/heads/head_paint.rgba
```

Paint layers of `head_paint.dds`: 0..7 the base heads (human, elf, dwarf, rat; f before m), one layer each. 8..13 hold the further faces, four side by
side per layer (256 x 1024 each, 8 px gutter) in the order of `FACES`; the vertex `uv.x` already points into its column. Adding a face at the end keeps
the earlier ones where they are.

`Proportion` in `heads.py` widens every head and gives the hair its volume.
