# MakeHuman assets (CC0)

Converted from the MakeHuman 1.x **assets**, released by their copyright holders under
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) in September 2020
(Copyright (C) 2020 Data Collection AB, Joel Palmius, Jonas Hauquier; http://www.makehumancommunity.org).
No MakeHuman program code is used (that code is AGPL and is not part of this project).

| File | Source | Converter |
|---|---|---|
| `makehuman.mhb` | `data/3dobjs/base.obj`, `data/targets/**` (macro, proportion, breast and detail targets), `data/rigs/default.mhskel` + `default_weights.mhw`; lash UVs from the system asset `eyelashes/eyelashes01` | `tools/import_makehuman.py` |
| `skin.dds` | system assets `skins/young_caucasian_{female,male}` (diffuse), `eyebrows/eyebrow002`, `eyebrows/eyebrow001`, `eyelashes/eyelashes01` | `tools/bake_human_skin.py`, then `mm_texbake --rgba … --dds …` |

Regenerate (MakeHuman data checkout + extracted `makehuman-system-assets`, kept outside the repo):

    uv run -q --with numpy python -I tools/import_makehuman.py <makehuman/data> assets/human/makehuman.mhb <system-assets>/eyelashes/eyelashes01
    uv run -q --with numpy --with pillow python -I tools/bake_human_skin.py <makehuman/data> <system-assets> /tmp/skin.rgba
    build-check/mm_texbake --rgba /tmp/skin.rgba --dds assets/human/skin.dds
