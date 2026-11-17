# MakeHuman assets (CC0)

Converted from the MakeHuman 1.x **assets**, released by their copyright holders under
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) in September 2020
(Copyright (C) 2020 Data Collection AB, Joel Palmius, Jonas Hauquier; http://www.makehumancommunity.org).
No MakeHuman program code is used (that code is AGPL and is not part of this project).

| File | Source | Converter |
|---|---|---|
| `makehuman.mhb` | `data/3dobjs/base.obj`, `data/targets/**` (macro, proportion, breast and detail targets), `data/rigs/default.mhskel` + `default_weights.mhw`; lash UVs from the system asset `eyelashes/eyelashes01` | `tools/import_makehuman.py` |
| `hair.mhh` | system assets `hair/{short01,short02,short03,short04,long01,braid01,ponytail01,bob01}` (`.obj`, `.mhclo` binding to the base mesh, `.mhmat`) + `data/3dobjs/base.obj`, `data/rigs/default.mhskel` and `makehuman.mhb` (binding check) | `tools/import_makehuman_hair.py` |
| `hair.dds` | the diffuse textures of the same hair styles: strand luminance, strand direction, coverage (1024² per style, BC7, 10.7 MB) | `tools/import_makehuman_hair.py`, then `mm_texbake --rgba … --dds …` |
| `skin.dds` | system assets `skins/young_caucasian_{female,male}` (diffuse), `eyebrows/eyebrow002`, `eyebrows/eyebrow001`, `eyelashes/eyelashes01` | `tools/bake_human_skin.py`, then `mm_texbake --rgba … --dds …` |
| `skin_normal.dds` | relief derived from the same two skin photos (band-passed luminance -> height -> tangent-space normal, 2048^2, BC5, 10.7 MB) | `tools/bake_human_skin.py` (4th argument), then `mm_texbake --rgba-normal … --dds …` |

Regenerate (MakeHuman data checkout + extracted `makehuman-system-assets`, kept outside the repo):

    uv run -q --with numpy python -I tools/import_makehuman.py <makehuman/data> assets/human/makehuman.mhb <system-assets>/eyelashes/eyelashes01
    uv run -q --with numpy --with pillow python -I tools/bake_human_skin.py <makehuman/data> <system-assets> /tmp/skin.rgba /tmp/skin_normal.rgba
    build-check/mm_texbake --rgba /tmp/skin.rgba --dds assets/human/skin.dds
    build-check/mm_texbake --rgba-normal /tmp/skin_normal.rgba --dds assets/human/skin_normal.dds
    uv run -q --with numpy --with pillow python -I tools/import_makehuman_hair.py <makehuman/data> <system-assets>/hair assets/human/makehuman.mhb assets/human/hair.mhh /tmp/hair.rgba
    build-check/mm_texbake --rgba /tmp/hair.rgba --dds assets/human/hair.dds
