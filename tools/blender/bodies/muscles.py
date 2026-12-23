"""The muscle relief of the human bodies, laid by hand stroke by stroke to match docs/concept/schuetze_body_slots.png
(the male's defined chest, abdomen, back, arms and legs; the female's soft clavicles, midline, spine and shoulder
blades). Heights are millimetres (male, female); a stroke with no height for a body is left out.

Bind bodies (the game's hand-sculpted shape, archetype 0 = male, 4 = female):
    build-check/mm_charview --archetype 0 --naked --body-obj <dir>/m/body.obj
    build-check/mm_charview --archetype 4 --naked --body-obj <dir>/f/body.obj
Run:  python -I tools/blender/bodies/muscles.py <dir> [out.json]
Writes assets/models/bodies/human_muscles.json, which tools/bake_muscle_relief.py bakes into assets/human/skin_muscle.dds."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_relief import Relief, Surface, write_strokes

MALE, FEMALE = 0, 1
GAIN = (1.15, 0.9)
GROOVE_WIDER, GROOVE_SHALLOWER = 1.9, 0.62


class Sculptor:
    """Lays strokes on one body; heights and depths come as (male, female) pairs."""

    def __init__(self, surface, gender):
        self.surface = surface
        self.gender = gender
        self.relief = Relief(surface)

    def torso(self, angle, t):
        return self.surface.torso(angle, t)

    def arm(self, t, angle):
        return self.surface.limb("upperarm", t, angle)

    def forearm(self, t, angle):
        return self.surface.limb("forearm", t, angle)

    def thigh(self, t, angle):
        return self.surface.limb("thigh", t, angle)

    def shin(self, t, angle):
        return self.surface.limb("shin", t, angle)

    def amount(self, heights):
        return heights[self.gender] * GAIN[self.gender]

    def belly(self, centre, toward, size, heights, sharpness=2.0, mirrored=True):
        if self.amount(heights) > 0:
            self.relief.belly(centre, toward, size, self.amount(heights), sharpness, mirrored)

    def groove(self, points, width, depths, mirrored=True, taper=0.2):
        if self.amount(depths) > 0:
            self.relief.groove(points, width * GROOVE_WIDER, self.amount(depths) * GROOVE_SHALLOWER, taper, mirrored)

    def ridge(self, points, width, heights, mirrored=True, taper=0.2):
        if self.amount(heights) > 0:
            self.relief.ridge(points, width, self.amount(heights), taper, mirrored)


def chest(s):
    t = s.torso
    s.belly(t(28, 0.67), t(62, 0.72), (0.07, 0.085, 0.075, 0.055), (10.0, 0.0), sharpness=2.5)
    s.belly(t(28, 0.8), t(65, 0.82), (0.05, 0.07, 0.03, 0.035), (4.0, 0.0))
    s.groove([t(3, 0.6), t(18, 0.592), t(34, 0.598), t(50, 0.635), t(62, 0.7)], 0.01, (6.0, 0.0))
    s.groove([t(0, 0.56), t(0, 0.72), t(0, 0.87)], 0.008, (3.0, 1.0), mirrored=False)
    s.groove([t(14, 0.865), t(32, 0.86), t(48, 0.85)], 0.009, (2.0, 0.0))
    s.ridge([t(6, 0.93), t(25, 0.915), t(45, 0.905), t(62, 0.9)], 0.007, (2.5, 2.0))
    s.groove([t(8, 0.885), t(28, 0.875), t(46, 0.87)], 0.01, (1.5, 1.6))
    s.groove([t(0, 0.955), t(0, 0.925)], 0.009, (2.5, 2.5), mirrored=False, taper=0.4)


def abdomen(s):
    t = s.torso
    for centre in (0.53, 0.42, 0.31):
        s.belly(t(21, centre), t(21, centre + 0.1), (0.03, 0.03, 0.03, 0.036), (5.0, 0.0), sharpness=2.6)
    s.belly(t(18, 0.1), t(18, 0.2), (0.1, 0.07, 0.03, 0.036), (3.0, 1.0), sharpness=2.2)
    s.groove([t(0, -0.05), t(0, 0.2), t(0, 0.4), t(0, 0.58)], 0.006, (2.5, 1.4), mirrored=False)
    for line, depths in ((0.475, (3.2, 0.6)), (0.365, (3.2, 0.0)), (0.255, (2.6, 0.0))):
        s.groove([t(1, line), t(14, line - 0.008), t(30, line), t(38, line + 0.015)], 0.007, depths, taper=0.12)
    s.groove([t(38, 0.58), t(40, 0.42), t(37, 0.27), t(28, 0.1), t(12, -0.06)], 0.009, (3.5, 0.8))
    s.groove([t(0, 0.215), t(0, 0.19)], 0.006, (4.5, 3.5), mirrored=False, taper=0.45)
    s.belly(t(58, 0.28), t(48, 0.1), (0.07, 0.08, 0.035, 0.04), (5.0, 1.2))
    s.groove([t(68, 0.13), t(55, 0.06), t(40, -0.02), t(24, -0.1)], 0.009, (4.5, 1.6))
    for row in (0.62, 0.555, 0.49):
        s.belly(t(64, row), t(50, row - 0.05), (0.022, 0.024, 0.012, 0.012), (1.5, 0.0))
    s.groove([t(70, 0.58), t(58, 0.53), t(52, 0.5)], 0.011, (0.9, 0.0))
    s.groove([t(70, 0.515), t(58, 0.465), t(52, 0.435)], 0.011, (0.9, 0.0))


def back(s):
    t = s.torso
    s.groove([t(180, -0.05), t(180, 0.3), t(180, 0.65), t(180, 0.95)], 0.008, (3.5, 2.0), mirrored=False)
    s.groove([t(180, 0.0), t(180, 0.22), t(180, 0.45)], 0.012, (3.5, 3.0), mirrored=False)
    s.belly(t(160, 0.22), t(162, 0.45), (0.17, 0.22, 0.026, 0.03), (8.0, 3.5))
    s.belly(t(132, 0.5), t(155, 0.24), (0.12, 0.16, 0.05, 0.06), (9.0, 1.2))
    s.groove([t(98, 0.6), t(106, 0.47), t(124, 0.32), t(148, 0.18)], 0.014, (2.0, 0.6))
    s.belly(t(150, 0.905), t(115, 0.95), (0.05, 0.07, 0.03, 0.035), (7.0, 1.5))
    s.belly(t(162, 0.66), t(168, 0.45), (0.12, 0.16, 0.035, 0.03), (4.5, 1.0))
    s.groove([t(168, 0.46), t(162, 0.57), t(152, 0.68), t(140, 0.78)], 0.01, (3.5, 1.0))
    s.ridge([t(164, 0.84), t(142, 0.86), t(120, 0.9)], 0.007, (2.0, 1.5))
    s.belly(t(147, 0.72), t(128, 0.76), (0.04, 0.05, 0.035, 0.03), (7.0, 2.0))
    s.belly(t(124, 0.66), s.arm(0.2, -150), (0.03, 0.05, 0.02, 0.02), (6.0, 0.8))
    s.groove([t(156, 0.665), t(136, 0.68), t(120, 0.72)], 0.007, (2.5, 0.6))
    s.groove([t(160, 0.85), t(159, 0.72), t(151, 0.62)], 0.009, (2.5, 2.4))
    s.groove([t(165, 0.035), t(162, 0.01)], 0.008, (1.5, 2.8), taper=0.45)


def glutes(s):
    t = s.torso
    s.belly(t(148, -0.08), s.thigh(0.12, 165), (0.07, 0.08, 0.06, 0.06), (4.0, 1.5))
    s.groove([s.thigh(0.16, -160), s.thigh(0.17, 180), s.thigh(0.15, 150)], 0.01, (2.5, 2.5))


def shoulders(s):
    a = s.arm
    s.belly(a(0.16, 35), a(0.45, 60), (0.06, 0.08, 0.032, 0.032), (6.0, 1.5))
    s.belly(a(0.14, 95), a(0.45, 90), (0.07, 0.09, 0.036, 0.036), (7.0, 2.0))
    s.belly(a(0.16, 150), a(0.42, 120), (0.06, 0.08, 0.032, 0.032), (5.0, 1.5))
    s.groove([a(0.04, 64), a(0.3, 76)], 0.007, (1.5, 0.0))
    s.groove([a(0.04, 124), a(0.3, 108)], 0.007, (1.5, 0.0))
    s.groove([a(0.08, 8), a(0.3, 32), a(0.46, 78), a(0.3, 124), a(0.1, 164)], 0.009, (3.5, 1.2))
    s.groove([s.torso(46, 0.86), a(0.05, -5), a(0.18, 0)], 0.008, (2.5, 0.8))


def arms(s):
    a, f = s.arm, s.forearm
    s.belly(a(0.58, 5), a(0.85, 0), (0.09, 0.07, 0.034, 0.034), (10.0, 1.8), sharpness=2.2)
    s.groove([a(0.45, 78), a(0.7, 76), a(0.92, 68)], 0.009, (4.0, 0.8))
    s.groove([a(0.3, -80), a(0.62, -78), a(0.9, -72)], 0.009, (3.5, 0.8))
    s.belly(a(0.45, -150), a(0.75, -172), (0.1, 0.08, 0.03, 0.03), (8.0, 1.4))
    s.belly(a(0.4, 140), a(0.65, 160), (0.08, 0.07, 0.028, 0.028), (8.0, 1.4))
    s.groove([a(0.55, -125), a(0.68, -165), a(0.68, 165), a(0.55, 125)], 0.009, (4.0, 0.8))
    s.groove([a(0.48, -150), a(0.62, -175)], 0.007, (1.5, 0.0))
    s.belly(f(0.2, 60), f(0.55, 40), (0.07, 0.12, 0.025, 0.025), (8.0, 1.6))
    s.belly(f(0.3, 125), f(0.65, 140), (0.08, 0.12, 0.025, 0.025), (6.0, 1.0))
    s.belly(f(0.28, -40), f(0.6, -30), (0.08, 0.13, 0.035, 0.035), (7.0, 1.2))
    s.groove([f(0.1, 30), f(0.5, 20), f(0.8, 10)], 0.008, (3.5, 0.6))
    s.groove([f(0.15, 95), f(0.7, 100)], 0.008, (3.0, 0.5))
    s.groove([f(0.1, -150), f(0.8, -140)], 0.008, (2.0, 0.6))


def legs(s):
    th, sh = s.thigh, s.shin
    s.belly(th(0.45, 0), th(0.8, 0), (0.17, 0.14, 0.03, 0.03), (6.0, 1.5), sharpness=2.3)
    s.belly(th(0.55, 60), th(0.85, 50), (0.2, 0.2, 0.04, 0.035), (7.0, 1.8))
    s.belly(th(0.82, -40), th(0.62, -15), (0.06, 0.1, 0.035, 0.035), (9.0, 2.5), sharpness=2.4)
    s.groove([th(0.03, 40), th(0.3, 5), th(0.55, -40), th(0.8, -80)], 0.009, (3.5, 1.0))
    s.groove([th(0.25, 30), th(0.55, 32), th(0.85, 22)], 0.008, (2.5, 0.6))
    s.groove([th(0.6, -15), th(0.88, -10)], 0.008, (2.5, 0.6))
    s.belly(th(0.25, -70), th(0.45, -80), (0.1, 0.15, 0.04, 0.04), (4.0, 1.0))
    s.groove([th(0.3, 95), th(0.9, 95)], 0.01, (2.5, 1.0))
    s.belly(th(0.55, 145), th(0.85, 150), (0.2, 0.18, 0.03, 0.035), (7.0, 1.2))
    s.belly(th(0.55, -150), th(0.85, -155), (0.2, 0.18, 0.03, 0.035), (7.0, 1.2))
    s.groove([th(0.4, 180), th(0.9, 180)], 0.009, (3.5, 0.6))
    s.belly(th(0.98, 0), th(1.08, 0), (0.025, 0.03, 0.025, 0.025), (4.0, 2.0))
    s.groove([th(0.9, -35), th(0.93, 0), th(0.9, 35)], 0.008, (2.0, 1.0))
    s.belly(sh(0.27, -145), sh(0.5, -160), (0.12, 0.15, 0.03, 0.03), (12.0, 2.5))
    s.belly(sh(0.25, 145), sh(0.45, 160), (0.11, 0.12, 0.028, 0.028), (10.0, 2.0))
    s.groove([sh(0.08, 180), sh(0.4, 180)], 0.008, (4.0, 0.8))
    s.groove([sh(0.45, -110), sh(0.53, -150), sh(0.56, 180), sh(0.5, 150), sh(0.42, 115)], 0.01, (3.5, 0.8))
    s.belly(sh(0.55, -105), sh(0.75, -110), (0.08, 0.12, 0.02, 0.02), (3.0, 1.0))
    s.belly(sh(0.5, 110), sh(0.7, 112), (0.08, 0.12, 0.02, 0.02), (3.0, 1.0))
    s.belly(sh(0.35, 35), sh(0.65, 30), (0.15, 0.15, 0.02, 0.022), (4.0, 1.2))
    s.ridge([sh(0.1, -10), sh(0.45, -12), sh(0.8, -15)], 0.006, (1.5, 0.8))
    s.groove([sh(0.1, 15), sh(0.4, 14), sh(0.7, 12)], 0.007, (2.0, 0.6))
    s.ridge([sh(0.65, 180), sh(0.8, 180), sh(0.95, 180)], 0.008, (2.5, 1.5))


def sculpt(surface, gender):
    s = Sculptor(surface, gender)
    for part in (chest, abdomen, back, glutes, shoulders, arms, legs):
        part(s)
    return s.relief.strokes


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    bind = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, "..", "..", "..", "assets", "models", "bodies", "human_muscles.json")
    bodies = {name: sculpt(Surface(os.path.join(bind, folder, "body.obj")), gender)
              for name, folder, gender in (("female", "f", FEMALE), ("male", "m", MALE))}
    write_strokes(out, bodies)
    for name, strokes in bodies.items():
        print(f"{name}: {len(strokes)} Striche")
    print(f"geschrieben: {os.path.normpath(out)}")


if __name__ == "__main__":
    main()
