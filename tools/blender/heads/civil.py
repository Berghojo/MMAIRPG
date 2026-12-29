"""Registry of the civilian hairstyles, manes, beards and automaton heads of docs/ZIVILKLEIDUNG.md (sheets
docs/concept/frisuren_*.png). Every hairstyle also gets a `<name>_hat` variant; heads.py builds what is listed here."""
from functools import partial

import carved as c
import carved_dwarves as d
import carved_ratfolk as r
import civil_automatons
import civil_beards
import civil_hair_d
import civil_hair_e
import civil_hair_h
import civil_manes
from civil_kit import cuffs, under_hat

TRIM, HAIR = 5, 8
FIXED, BEARD, TAIL = 0, 2, 4
RACES = (("hair_h_", civil_hair_h.STYLES, c.HUMAN_SKULL), ("hair_e_", civil_hair_e.STYLES, c.ELF_SKULL), ("hair_d_", civil_hair_d.STYLES, d.SKULL), ("mane_r_", civil_manes.STYLES, r.SKULL))
SOFTENED = {"hair_tousled_hat"}
SMOOTH = {"hair_h_bun", "hair_h_curls", "hair_e_half_up", "hair_e_swept_braids", "hair_e_crown_bun",
          "hair_d_crest_braid", "hair_d_twin_braids", "hair_d_crown"}


def styles():
    for _, table, skull in RACES:
        for name, entry in table.items():
            yield name, skull, *entry


def pressed(factory, skull):
    clay = factory(True)
    under_hat(clay, skull)
    return clay


def cuffed(bands, hat):
    return cuffs(*bands(hat))


def skull_of(name):
    return next((skull for prefix, _, skull in RACES if name.startswith(prefix)), None)


def blurs(name):
    listed = name.startswith(("beard_c_", "auto_")) or name in SOFTENED or skull_of(name) is not None
    return (0, 3, 6, 9) if listed else (0,)


def register(heads, hairstyles):
    for name, clays in civil_automatons.HEADS.items():
        heads[name] = civil_automatons.entry(*clays)
    for name, skull, factory, tail, *bands in styles():
        purpose = TAIL if tail else FIXED
        for suffix, hat, build in (("", False, partial(factory, False)), ("_hat", True, partial(pressed, factory, skull))):
            parts = [(HAIR, purpose, build)]
            if bands:
                parts.append((TRIM, purpose, partial(cuffed, bands[0], hat)))
            hairstyles[name + suffix] = parts
    for name, ((clay, bands),) in civil_beards.STYLES.items():
        hairstyles[name] = [(HAIR, BEARD, clay)] + ([(TRIM, BEARD, bands)] if bands else [])
