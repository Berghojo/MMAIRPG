"""Exports the two reference bodies the civilian garments are modelled on: the hand-made body shape without the figure
proportions (head scale and torso length 1), written beside them as authoring.mhc.

Usage: python -I civil_reference.py <path to mm_charview>
Writes build/outfit_reference/{authoring.mhc,body_m.obj,body_f.obj}."""
import os
import struct
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ARCHETYPES = {"m": "0", "f": "4"}
OFFSET_BYTES = 12


def without_proportions(table):
    version, count = struct.unpack_from("<II", table, 4)
    if table[:4] != b"MMCF" or version != 4:
        raise SystemExit("assets/models/bodies/human.mhc is not a version 4 body shape table")
    out, at = bytearray(table[:12]), 12
    for _ in ("female", "male"):
        head = table[at:at + 12]
        inset, arm, _, _ = struct.unpack_from("<4f", table, at + 12)
        offsets = table[at + 28:at + 28 + count * OFFSET_BYTES]
        out += head + struct.pack("<4f", inset, arm, 1.0, 1.0) + offsets
        at += 28 + count * OFFSET_BYTES
    return bytes(out)


def main():
    charview = os.path.abspath(sys.argv[1])
    target = os.path.join(ROOT, "build", "outfit_reference")
    os.makedirs(target, exist_ok=True)
    shape = os.path.join(target, "authoring.mhc")
    with open(os.path.join(ROOT, "assets", "models", "bodies", "human.mhc"), "rb") as source, open(shape, "wb") as out:
        out.write(without_proportions(source.read()))
    for gender, archetype in ARCHETYPES.items():
        subprocess.run([charview, "--archetype", archetype, "--naked", "--body-obj", os.path.join(target, f"body_{gender}.obj")],
                       cwd=ROOT, env={**os.environ, "MM_HUMAN_BODY_SHAPE": shape, "MM_ASSETS": os.path.join(ROOT, "assets")}, check=True)


if __name__ == "__main__":
    main()
