# Carved heads

Target: `docs/concept/koepfe_frauen.png` and `koepfe_maenner.png`. Every head, hairstyle and beard is a fixed model, written in millimetres from the nose tip
(x outward, y up, z forward).

- `../mm_clay.py`: the clay (add, cut, soften, locks, braids) and its casting into a mesh
- `carve_kit.py`: block, nose, eye, lips, ear; `front_paint.py`: the painted face as seen from the front
- `carved.py` (human, elf), `carved_dwarves.py`, `carved_ratfolk.py`, `carved_automatons.py`, `carved_styles.py` (more hair and beards)
- `heads.py`: the list of all heads and hairstyles and the writer of the `.mmh` files
- `civil.py` (registry), `civil_kit.py` (waves, curls, braids, brass cuffs, the hat envelope), `civil_hair_{h,e,d}.py`, `civil_manes.py`,
  `civil_beards.py`, `civil_automatons.py`: the civilians of docs/ZIVILKLEIDUNG.md after `docs/concept/frisuren_*.png`. Every hairstyle
  also builds `<name>_hat`: above the line y = 68 + 0.22 (z + 100) it lies within 4.5 mm of the skull, the lengths stay.

```
python -I tools/blender/heads/heads.py                 # everything, about ten minutes; or single names, `paint` for the faces
mm_texbake --rgba assets/models/heads/head_paint.rgba --dds assets/models/heads/head_paint.dds && rm assets/models/heads/head_paint.rgba
```

`Proportion` in `heads.py` brings the human, elf and dwarf faces to the measurements of the sheets (`LONGER`: nose base, mouth, chin) and gives the hair its volume.
