#!/usr/bin/env python3
"""Pictures of the 192 legendary items for the equipment window, taken from the real models.
Runs `mm_charview --symbol` for every collection, class and slot and packs the tiles in item order
(collection, class, slot) into assets/legendary/icons.png, COLUMNS per row.

    python3 tools/bake_legendary_icons.py [build-check/mm_charview]"""
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

from PIL import Image, ImageFilter

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
COLLECTIONS = ("erzbischof", "schmiedefuerst", "admiral", "schrottbaron", "uhrwerkmonarch", "hueter", "reaktorkoloss", "finsternis")
FIGURE_OF_CLASS = (1, 2, 3, 0)  # showcase figures in the order of ClassId: Bollwerk, Feldscher, Klinge, Schuetze
SLOTS = (0, 1, 2, 3, 4, 6)  # EquipSlot per GearSlot
COLUMNS, TILE, SUPERSAMPLING = 24, 96, 4


def picture(viewer, folder, index):
    collection, rest = divmod(index, len(FIGURE_OF_CLASS) * len(SLOTS))
    cls, slot = divmod(rest, len(SLOTS))
    path = os.path.join(folder, f"{index}.png")
    subprocess.run([viewer, "--archetype", str(FIGURE_OF_CLASS[cls]), "--legendaer", COLLECTIONS[collection], "--symbol", str(SLOTS[slot]),
                    "--size", str(TILE * SUPERSAMPLING), "--out", path], check=True, stdout=subprocess.DEVNULL)
    tile = Image.open(path).convert("RGBA").resize((TILE - 6, TILE - 6), Image.LANCZOS)
    framed = Image.new("RGBA", (TILE, TILE))
    framed.paste(tile, (3, 3))
    edge = Image.new("RGBA", (TILE, TILE), (8, 7, 9, 0))
    edge.putalpha(framed.getchannel("A").filter(ImageFilter.MaxFilter(3)))
    return Image.alpha_composite(edge, framed)


def main():
    viewer = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build-check", "mm_charview")
    count = len(COLLECTIONS) * len(FIGURE_OF_CLASS) * len(SLOTS)
    atlas = Image.new("RGBA", (COLUMNS * TILE, (count + COLUMNS - 1) // COLUMNS * TILE))
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(os.cpu_count()) as pool:
        for index, tile in enumerate(pool.map(lambda k: picture(viewer, folder, k), range(count))):
            atlas.paste(tile, (index % COLUMNS * TILE, index // COLUMNS * TILE))
    atlas.save(os.path.join(ROOT, "assets", "legendary", "icons.png"), optimize=True)
    print("icons.png", atlas.size)


if __name__ == "__main__":
    main()
