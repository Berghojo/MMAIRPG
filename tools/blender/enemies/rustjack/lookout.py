"""Rustjack-Spaeher (Lookout, level 5): long torn leather coat, aviator hood with goggles, red scarf, chest harness,
a rack of blue vials on the belt and a brass basket of signal crystals in the left hand."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from rustjack_common import *  # noqa: E402,F403

LEAN = {"chest": (0.90, 1.0, 0.94), "spine": (0.93, 1.0, 0.95), "upperarm_l": (0.86, 1.0, 0.86), "upperarm_r": (0.86, 1.0, 0.86),
        "forearm_l": (0.94, 1.0, 0.94), "forearm_r": (0.94, 1.0, 0.94), "head": (1.04, 1.04, 1.04), "thigh_l": (0.92, 1.0, 0.92),
        "thigh_r": (0.92, 1.0, 0.92)}


def build():
    fig = Figure("lookout", body_path(), LEAN)
    human_head(fig)
    beard(fig, "hair_dark", length=0.006, width=0.1, thick=0.005)
    trousers(fig, "cloth_black")
    boots(fig, "leather_dark", top=0.40)
    jacket(fig, "leather_brown", lift=0.014, sleeve_end=0.55)
    gloves(fig, "leather_dark")
    bracers(fig, "leather_dark", "brass")
    turn = 2 * math.pi
    coat_tails(fig, "coat_brown", top=1.04, hem=0.40, gap=0.42, ragged=0.055,
               panels=[(0.42, 1.25, "leather_brown"), (1.25, 2.55, "coat_brown"), (2.55, 3.55, "leather_brown"), (3.55, 4.75, "leather_patch"),
                       (4.75, turn - 0.42, "coat_brown")])
    belt(fig, 1.0, "leather_dark")
    lapels(fig, 1.02, fig.joints["neck"].y, "coat_brown", "leather_patch", inner=0.30, spread=0.85, lift=0.017)
    harness(fig, "leather_dark")
    scrap_patch(fig, 1.32, 2.75, (0.045, 0.05), "leather_patch", turn=0.2)
    scrap_patch(fig, 1.13, -0.75, (0.035, 0.03), "leather_patch", turn=-0.15)
    scarf(fig, "cloth_red")
    aviator_hood(fig, "leather_brown")
    goggles(fig, on_brow=True)
    for side in (1, -1):
        shoulder_cap(fig, side, "leather_patch", size=0.92)
    pouch(fig, 0.95, 0.99, "leather_brown")
    pouch(fig, -0.95, 0.99, "leather_brown")
    for angle in (-0.36, -0.50, -0.64):
        vial(fig, angle, 0.985)
    pouch(fig, 2.3, 0.97, "canvas", size=1.35)
    crystal_basket(fig, "hand_l")
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    finish(build(), tile=1, budgets=(55000, 12800, 4400))
