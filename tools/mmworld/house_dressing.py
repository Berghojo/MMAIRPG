"""What people hang on their houses: shutters and flower boxes at the windows, a trade sign over the shop door.

A house keeps one colour of shutters and one kind of flowers; which houses have them follows from their place in the street.
"""

import math

from .kit import BAY

SILL, TOWN_MID_SILL, TOWN_ATTIC_SILL = 0.98, 0.72, 0.70
SHUTTER_SHARE = {"baroque": 0.30, "civic": 0.45, "brick": 0.55, "harbor": 0.70, "rural": 0.80, "palace": 0.40, "residence": 0.60, "soot": 0.25}
FLOWER_SHARE = {"baroque": 0.45, "civic": 0.50, "brick": 0.40, "harbor": 0.50, "rural": 0.75, "palace": 0.45, "residence": 0.60, "science": 0.30, "minster": 0.30}
SHUTTERS = {"harbor": ("blue", "blue", "red", "green"), "rural": ("green", "red", "green", "blue"), "soot": ("red", "green")}
TOWN_SHUTTERS = ("green", "blue", "red")
FLOWERS = ("red", "white")
WINDOW_FLOWER_SHARE = 0.55
HIGHEST_FLOWERS = 3
TRADES = ("pretzel", "boot", "key", "tankard", "cogwheel")
SIGN_STYLES_WITHOUT = ("atoxic",)


def _share(seed):
    return seed / 2.0 ** 32


class HouseDressing:
    def __init__(self, district, placer, b, fixed_hash):
        self.d, self.p, self.b, self.fixed_hash = district, placer, b, fixed_hash
        self.key = (round(b.x, 1), round(b.z, 1))
        seed = fixed_hash("fenster", *self.key)
        colours = SHUTTERS.get(b.style, TOWN_SHUTTERS)
        self.shutters = colours[seed // 7 % len(colours)] if _share(seed) < SHUTTER_SHARE.get(b.style, 0.0) else None
        seed = fixed_hash("blumen", *self.key)
        self.flowers = FLOWERS[seed // 7 % len(FLOWERS)] if _share(seed) < FLOWER_SHARE.get(b.style, 0.0) else None

    def _put(self, piece, origin, along, lift, yaw, storey):
        ox, oy, oz = origin
        self.p.put(self.b, self.d.kit_glb("any", "prop_" + piece), ox + math.cos(yaw) * along, oy + lift, oz - math.sin(yaw) * along, yaw, "deco", storey=storey)

    def window(self, origin, yaw, bay, storey, sill, shutters=True, flowers=True):
        if shutters and self.shutters:
            self._put(f"window_shutters_{self.shutters}", origin, BAY / 2, sill, yaw, storey)
        if flowers and self.flowers and 0 < storey <= HIGHEST_FLOWERS and _share(self.fixed_hash(*self.key, bay, storey)) < WINDOW_FLOWER_SHARE:
            self._put(f"window_flowers_{self.flowers}", origin, BAY / 2, sill, yaw, storey)

    def trade_sign(self, origin, yaw, storey):
        if self.b.style in SIGN_STYLES_WITHOUT:
            return
        trade = "tankard" if self.b.use == "tavern" else TRADES[self.fixed_hash("zunft", *self.key) % len(TRADES)]
        self._put(f"guild_sign_{trade}", origin, BAY, 0.0, yaw, storey)
