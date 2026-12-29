# Imported hairstyles

| File | Original | Author | Licence | Source |
|---|---|---|---|---|
| `tousled.obj` | hair_06 (`culturalibre_hair_06`, original by swift502) | culturalibre | CC0 | MakeHuman community asset pack Hair 01, https://static.makehumancommunity.org/assets/assetpacks/hair01.html |

Only files whose own header and the pack page both say CC0 are taken: several others of the same pack carry an AGPL or
CC-BY note in their header. `imported_hair.py` fits them to the skull and `heads.py` writes the engine files.

| File | Original | Author | Licence | Source |
|---|---|---|---|---|
| `head_woman.npz`, `head_man.npz` | `GEO-body_female_realistic`, `GEO-body_male_realistic` of Human Base Meshes bundle v1.4.1 | Blender Studio | CC0 | https://www.blender.org/download/demo-files/ |

`take_heads.py` cuts the two heads out of the bundle's `.blend` (points with normals); `borrowed_heads.py` builds our heads from them.
