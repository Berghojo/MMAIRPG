# Outfit meshes

Hand-modelled skinned garments: `<name>.mmm` (mesh with LODs and material roles), `<name>.mmb` (binding to the body) and
the `.blend` scene. All of them are authored in this repository by the scripts under `tools/blender/outfits/`; no
third-party meshes are included. The reference body they are fitted to is MakeHuman-based (assets CC0, see
`assets/human/README.md`). After a change of the bodies all garments are exported again; the `.blend` scenes are only refreshed
together with a change of their own shape, the scripts are the source.

## Civilian garments (`civil_<id>_{m,f}`)

Ids, layers, material roles, lifts and budgets: `docs/ZIVILKLEIDUNG.md`. Regenerate (needs `bpy==5.3.0`, numpy, pillow
and a built `mm_charview`):

    python -I tools/blender/outfits/civil_reference.py build-check/mm_charview
    for set in shirts coats legs gear heads; do python -I tools/blender/outfits/civil_$set.py; done

`MM_PIECES=coat_long,hood` limits a script to these ids. Look at pieces worn together (front, three quarters, side, back):

    python -I tools/blender/outfits/civil_preview.py /tmp/preview.png m shirt_plain,coat_long,boots_tall
