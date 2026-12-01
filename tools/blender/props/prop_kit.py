import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, new_scene, preview, save_and_export


def author(name, lod_count, build, views, target, lens=40):
    """Builds every LOD of one projectile or thrown prop and writes assets/models/props/<name>.{blend,mmm}; props fly
    along +Z (their forward axis) with the centre of mass at the origin."""
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "props")
    new_scene(lod_count)
    for lod in range(lod_count):
        build(Model(lod), lod)
    save_and_export(os.path.join(out_dir, f"{name}.blend"), os.path.join(out_dir, f"{name}.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        for lod in range(lod_count):
            preview(os.path.join(preview_dir, f"{name}.png"), lod, views=views, target=target, lens=lens)
