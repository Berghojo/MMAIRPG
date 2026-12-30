"""Closed helms that share nothing but the size of the head: each has a face of its own instead of the gas mask of heavy_helm.py.
CrossHelm (a crusader's pot), ProwHelm (a pointed visor), BarredHelm (a king's grille over a dark face), LeafHelm (T-shaped opening
between cheek plates), WelderHelm (a flat shield with one slit), PotHelm (a welded bucket), OniHelm (samurai bowl over a demon mask)."""
import math

from heavy_helm import CHIN, HALF_DEPTH, HALF_WIDTH, HeavyHelm, HeavyParts, bell, height
from helm_fittings import SKIN
from plate_kit import shell, smoothstep, sweep
from relic_badges import facing, flat



class Smooth(HeavyHelm):
    """A bowl without brow, cheeks or snout; the faces below add their own shape."""

    def __init__(self, top=0.246, swell=2.0, taper=2.0, straight=0.0):
        super().__init__(top, swell, taper)
        self.straight = straight

    def reach(self, y):
        r = super().reach(y)
        return r + (1.04 - r) * self.straight if y < 0.112 else r

    @staticmethod
    def slant(a, y):
        return 0.0

    def relief(self, a, y):
        return 0.0


class CrossHelm(Smooth):
    def __init__(self):
        super().__init__(0.232, 5.0, 2.6, 0.7)

    def relief(self, a, y):
        return 0.026 * max(0.0, 1.0 - abs(a) / 0.85) * (1.0 - 0.7 * smoothstep(0.12, 0.21, y))


class ProwHelm(Smooth):
    def __init__(self):
        super().__init__(0.262, 2.0, 1.7)

    def relief(self, a, y):
        a = abs(a)
        point = 0.066 * max(0.0, 1.0 - a / 0.95) ** 1.25 * bell(y, -0.030, 0.075)
        return point + 0.010 * bell(y, 0.086, 0.014) * (1.0 - smoothstep(0.9, 1.4, a)) - 0.008 * bell(y, 0.060, 0.012) * (1.0 - smoothstep(0.8, 1.1, a))


class BarredHelm(Smooth):
    def relief(self, a, y):
        inside = (1.0 - smoothstep(0.72, 0.86, abs(a))) * smoothstep(-0.115, -0.095, y) * (1.0 - smoothstep(0.086, 0.104, y))
        return -0.022 * inside + 0.008 * bell(abs(a), 0.92, 0.08) * (1.0 - smoothstep(0.09, 0.13, y))


class LeafHelm(Smooth):
    def __init__(self):
        super().__init__(0.268, 2.0, 1.8)

    @staticmethod
    def slant(a, y):
        return 0.020 * min(abs(a) / 0.8, 1.0) * (1.0 - smoothstep(0.9, 1.4, abs(a))) * bell(y, 0.060, 0.050)

    def relief(self, a, y):
        a = abs(a)
        nose = 0.020 * (1.0 - smoothstep(0.05, 0.13, a)) * smoothstep(-0.020, 0.010, y) * (1.0 - smoothstep(0.10, 0.15, y))
        cheeks = 0.014 * bell(a, 0.45, 0.30) * bell(y, -0.080, 0.070)
        return nose + cheeks + 0.012 * bell(y, 0.092, 0.016) * (1.0 - smoothstep(0.9, 1.3, a))


class WelderHelm(Smooth):
    def relief(self, a, y):
        a = abs(a)
        flat = 0.166 / math.cos(min(a, 0.70)) - HALF_DEPTH * self.reach(min(y, 0.112))
        return flat * (1.0 - smoothstep(0.56, 0.74, a)) * (1.0 - smoothstep(0.105, 0.135, y))


class PotHelm(Smooth):
    def __init__(self):
        super().__init__(0.206, 8.0, 3.5, 1.0)

    def relief(self, a, y):
        return 0.005 * math.sin(3 * a + 1.0) + 0.004 * math.sin(5 * a) * smoothstep(0.0, 0.2, y)


class OniHelm(HeavyHelm):
    """The mask below the bowl: bulging brow, round cheeks, a wide open mouth and a jutting chin."""

    PLATED = False

    def __init__(self):
        super().__init__(top=0.262, swell=2.0, taper=1.8, snout=0.0, brow=0.024)

    @staticmethod
    def slant(a, y):
        return 1.5 * HeavyHelm.slant(a, y)

    def relief(self, a, y):
        base, a = super().relief(a, y), abs(a)
        cheeks = 0.020 * bell(a, 0.52, 0.20) * bell(y, -0.012, 0.022)
        nose = 0.014 * bell(a, 0.0, 0.10) * bell(y, 0.000, 0.022)
        mouth = -0.020 * (1.0 - smoothstep(0.42, 0.56, a)) * bell(y, -0.072, 0.017)
        chin = 0.026 * bell(a, 0.0, 0.22) * bell(y, -0.128, 0.026)
        lips = 0.010 * (1.0 - smoothstep(0.50, 0.66, a)) * (bell(y, -0.046, 0.008) + bell(y, -0.099, 0.008))
        return base + cheeks + nose + mouth + chin + lips


class FaceParts(HeavyParts):
    def slit(self, a0, a1, low, high, slot="GLOW", lift=SKIN + 0.0012, across=16, frame_radius=0.0042):
        """A glowing or dark opening with a rolled edge. low, high: heights or functions of 0..1 along it."""
        lower, upper = (f if callable(f) else (lambda u, f=f: f) for f in (low, high))
        n = (across, max(4, across // 2), max(2, across // 4))[self.lod]
        self.far(slot, [shell(self.helm.strip(a0, a1, lower, upper, lift), n, 1, 0.002)])
        if frame_radius:
            m = max(4, n)
            loop = [self.helm.spot(a0 + (a1 - a0) * k / m, lower(k / m), lift + 0.002)[0] for k in range(m + 1)] + [self.helm.spot(a1 - (a1 - a0) * k / m, upper(1 - k / m), lift + 0.002)[0] for k in range(m + 1)]
            self.add(self.trim, [sweep(frame_radius, loop, 5, closed=True)])

    def edge_line(self, stops, radius, lift=SKIN, count=14, slot=None):
        self.add(slot or self.trim, [sweep(radius, self.helm.line(stops, lift, count), 6)])

    def holes(self, a, y, rows, columns):
        for side in (-1, 1):
            self.sieve(side, a, y, rows, columns, lift=SKIN)

    def ribs(self, count, low, high, radius=0.0048, spread=math.pi):
        """Raised seams that run up the bowl to its crown."""
        lines = []
        for k in range(count):
            a = -spread + 2 * spread * k / count
            lines.append(sweep(radius, self.helm.line([(a, low), (a, (low + high) / 2), (a, high)], SKIN, 7), 5))
        self.add(self.trim, lines)

    def neck_lames(self, rows, half_open=0.95, y=0.060, step=0.036, flare=0.026):
        """The flared neck guard of a samurai: broad lames round back and sides, short enough to leave the neck free."""
        for k in range(rows):
            top, reach = y - step * k, 0.010 + 0.62 * flare * k

            def lame(u, v, top=top, reach=reach):
                a = half_open + (2 * math.pi - 2 * half_open) * u
                out = reach + (flare + 0.008) * v
                return ((HALF_WIDTH * 1.06 + out) * math.sin(a), height(top - (step + 0.012) * v), 0.010 + (HALF_DEPTH * 1.04 + out * 0.9) * math.cos(a)), (math.sin(a), 0.4, math.cos(a))

            self.far(self.metal, [shell(lame, (14, 12, 7)[self.lod], 1, 0.006)])
            self.add(self.trim, [sweep(0.0042, [lame(j / 9, 1.0)[0] for j in range(10)], 5)])


def crescent(centre, spread, tall, width, lod):
    """One flat blade like a lying moon: broad at the brow, both tips high and slightly turned in."""
    count = (28, 14, 8)[lod]
    outer, inner = [], []
    for k in range(count + 1):
        a = math.radians(-152 + 304 * k / count)
        x, y = spread * math.sin(a), tall * 0.5 * (1.0 - math.cos(a))
        wide = width * max(1.0 - (abs(a) / math.radians(152)) ** 1.8, 0.0) + 0.0015
        outer.append((x, y))
        inner.append((x * (1.0 - wide / spread), y + wide * math.cos(a)))
    moon = flat(outer + inner[::-1], 0.0035)
    moon.transform(facing(centre, (0.0, 0.16, 1.0)))
    return [moon]


__all__ = ["BarredHelm", "CHIN", "CrossHelm", "FaceParts", "LeafHelm", "OniHelm", "PotHelm", "ProwHelm", "WelderHelm", "crescent"]
