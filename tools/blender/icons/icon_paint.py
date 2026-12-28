import numpy as np

TAU = 2 * np.pi
WHITE = np.array([1.0, 1.0, 1.0])
LUMA = np.array([0.2126, 0.7152, 0.0722])
ENERGY, HEAT = 0.5, 0.16
GRAIN = np.random.default_rng(7).random((128, 128))


def colour(rgb):
    return np.array([int(rgb[k:k + 2], 16) / 255 for k in (0, 2, 4)]) ** 2.2


def smooth(low, high, x):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def grain(u, v):
    a, b = np.floor(u).astype(int), np.floor(v).astype(int)
    s, t = u - a, v - b
    s, t = s * s * (3 - 2 * s), t * t * (3 - 2 * t)
    pick = lambda i, j: GRAIN[(b + j) % 128, (a + i) % 128]
    return (pick(0, 0) * (1 - s) + pick(1, 0) * s) * (1 - t) + (pick(0, 1) * (1 - s) + pick(1, 1) * s) * t


def cloud(u, v, octaves=5):
    total, weight = 0, 0.5
    for k in range(octaves):
        total = total + weight * grain(u * 2 ** k + 17.3 * k, v * 2 ** k + 9.1 * k)
        weight /= 2
    return total


def blurred(image, radius):
    if radius < 0.5:
        return image
    reach = int(radius * 3)
    kernel = np.exp(-0.5 * (np.arange(-reach, reach + 1) / radius) ** 2)
    kernel /= kernel.sum()
    size = 2 * image.shape[0]
    spectrum = np.fft.rfft(kernel, size)
    for axis in (0, 1):
        shape = [1, 1, 1]
        shape[axis] = -1
        padded = np.fft.irfft(np.fft.rfft(image, size, axis=axis) * spectrum.reshape(shape), size, axis=axis)
        image = np.take(padded, range(reach, reach + image.shape[0]), axis=axis)
    return image


def brushed(image, radius):
    """Kuwahara filter: every spot takes the calmest of its four neighbourhoods, which leaves brush-like patches with firm edges."""
    span = radius + 1
    padded = np.pad(image, ((radius + 1, radius), (radius + 1, radius), (0, 0)), mode="edge")
    light = (padded @ LUMA)[..., None]
    sums = np.cumsum(np.cumsum(np.concatenate([padded, light, light * light], 2), 0), 1)
    size = image.shape[0]
    best, calmest = np.zeros_like(image), np.full((size, size), np.inf)
    for down in (0, radius):
        for right in (0, radius):
            y0, x0 = np.arange(size) + down, np.arange(size) + right
            box = sums[np.ix_(y0 + span, x0 + span)] - sums[np.ix_(y0, x0 + span)] - sums[np.ix_(y0 + span, x0)] + sums[np.ix_(y0, x0)]
            box = box / span ** 2
            unrest = box[..., 4] - box[..., 3] ** 2
            calmer = unrest < calmest
            best[calmer], calmest[calmer] = box[..., :3][calmer], unrest[calmer]
    return best


class Canvas:
    """Light on a square from -1 to 1 (y up). Energy is added, solid things cover."""

    def __init__(self, size):
        self.size = size
        line = (np.arange(size) + 0.5) / size * 2 - 1
        self.x, self.y = np.meshgrid(line, -line)
        self.light = np.zeros((size, size, 3))

    def polar(self, at=(0, 0), tilt=0.0, flat=1.0):
        x, y = self.x - at[0], self.y - at[1]
        c, s = np.cos(np.radians(tilt)), np.sin(np.radians(tilt))
        x, y = x * c + y * s, (y * c - x * s) / flat
        return np.hypot(x, y), np.arctan2(y, x)

    def add(self, strength, tone, hot=0.35):
        strength = np.clip(strength, 0, None)[..., None]
        self.light = self.light + ENERGY * strength * tone + HEAT * hot * np.minimum(strength, 3) ** 3 * (0.6 * WHITE + 0.4 * tone)

    def cover(self, tone, share):
        share = np.clip(share, 0, 1)
        share = share[..., None] if share.ndim == 2 else share
        self.light = self.light * (1 - share) + tone * share

    def stand(self, picture, coverage, glow=None, halo=0.0, shade=0.55, edge=0.9):
        dark = blurred(coverage, 0.035 * self.size)
        self.light = self.light * (1 - shade * dark * (1 - coverage))
        if halo:
            self.light = self.light + halo * blurred(coverage, 0.05 * self.size) * (1 - coverage) * glow
        step = max(2, self.size // 110)
        lit = np.clip(coverage - np.roll(coverage, (step, step), (0, 1)), 0, 1)
        backlit = np.clip(coverage - np.roll(coverage, (-step, -step), (0, 1)), 0, 1)
        painted = picture + edge * lit * (0.55 * WHITE + (0.45 * glow if glow is not None else 0)) + (0.8 * edge * backlit * glow if glow is not None else 0)
        self.light = self.light * (1 - coverage) + painted

    def wash(self, middle, edge, at=(0, 0), reach=1.3, streaks=1.2, turn=1.5):
        d, a = self.polar(at)
        swirl = cloud((np.cos(a + turn * d) * d + 2) * 2.2, (np.sin(a + turn * d) * d + 2) * 2.2)
        near = np.exp(-(d / reach * 1.7) ** 2) * (0.35 + streaks * swirl)
        self.light = self.light + edge * (0.25 + 0.7 * swirl)[..., None] + middle * 0.8 * near[..., None]

    def rays(self, tone, at=(0, 0), strength=0.6, count=26, reach=1.2, inner=0.1):
        d, a = self.polar(at)
        turn = (a / TAU + 0.5) * count
        beam = (grain(turn, np.full_like(a, 3.5)) * smooth(0, 1, count - turn) + grain(turn - count, np.full_like(a, 3.5)) * smooth(1, 0, count - turn)) ** 3
        self.add(strength * beam * np.exp(-d / reach * 2) * smooth(inner * 0.4, inner * 1.6, d), tone, 0.1)

    def slash(self, tone, radius, width, start, sweep, at=(0, 0), tilt=0.0, flat=1.0, strength=2.0, seed=0.0):
        d, a = self.polar(at, tilt, flat)
        along = np.mod(a - np.radians(start), TAU) / np.radians(sweep)
        inside = along < 1
        belly = np.where(inside, np.sin(np.pi * np.clip(along, 0, 1)) ** 0.7, 0) * width + 1e-4
        depth = (radius - d) / belly
        hair = 0.15 + 1.25 * grain(d * 40 + seed, along * 3 + seed)
        body = np.where((depth > 0) & (depth < 1), np.clip(1 - depth, 0, 1) ** 1.7 * hair, 0)
        edge = np.exp(-(depth / 0.09) ** 2) * inside * smooth(0, 0.12, np.minimum(along, 1 - along))
        self.add(strength * (body * 0.75 + edge * 0.85), tone, 0.35)

    def ring(self, tone, radius, width, at=(0, 0), tilt=0.0, flat=1.0, strength=1.5, rough=0.5):
        d, a = self.polar(at, tilt, flat)
        wobble = cloud(np.cos(a) * 2 + 5, np.sin(a) * 2 + 5) - 0.5
        self.add(strength * np.exp(-((d - radius - 0.06 * rough * wobble) / width) ** 2) * (1 - rough * grain(a / TAU * 60 + 60, d * 9)), tone)

    def orb(self, tone, at, radius, strength=2.0):
        d, _ = self.polar(at)
        self.add(strength * np.exp(-(d / radius) ** 2) + 0.35 * strength * np.exp(-d / radius * 0.8), tone)

    def streak(self, tone, start, end, width, strength=1.8, hot=0.35):
        p, q = np.array(start, float), np.array(end, float)
        way = q - p
        t = np.clip(((self.x - p[0]) * way[0] + (self.y - p[1]) * way[1]) / (way @ way), 0, 1)
        d = np.hypot(self.x - p[0] - t * way[0], self.y - p[1] - t * way[1])
        self.add(strength * np.exp(-(d / (width * (0.12 + 0.88 * t))) ** 2) * smooth(0, 0.3, t), tone, hot)

    def sparks(self, tone, at, count, near, far, seed, width=0.014, strength=1.7, middle=0.0, spread=360.0):
        dice = np.random.default_rng(seed)
        for _ in range(count):
            angle = np.radians(middle + (dice.random() - 0.5) * spread)
            way = np.array([np.cos(angle), np.sin(angle)])
            begin = near + (far - near) * dice.random() ** 1.5 * 0.8
            length = (far - near) * (0.1 + 0.28 * dice.random())
            self.streak(tone, at + way * begin, at + way * (begin + length), width * (0.35 + 0.8 * dice.random()), strength)

    def bolt(self, tone, points, width, seed, strength=2.0, rough=0.16):
        dice = np.random.default_rng(seed)
        line = [np.array(p, float) for p in points]
        for _ in range(5):
            finer = [line[0]]
            for p, q in zip(line, line[1:]):
                side = np.array([p[1] - q[1], q[0] - p[0]])
                finer += [(p + q) / 2 + side * (dice.random() - 0.5) * 2 * rough, q]
            line = finer
        nearest = np.full(self.x.shape, np.inf)
        for k, (p, q) in enumerate(zip(line, line[1:])):
            way = q - p
            t = np.clip(((self.x - p[0]) * way[0] + (self.y - p[1]) * way[1]) / (way @ way + 1e-9), 0, 1)
            thick = 1 - 0.75 * (k + t) / len(line)
            nearest = np.minimum(nearest, np.hypot(self.x - p[0] - t * way[0], self.y - p[1] - t * way[1]) / thick)
        self.add(strength * (np.exp(-(nearest / width) ** 2) + 0.22 * np.exp(-nearest / width / 4)), tone, 0.5)

    def flame(self, tone, at, wide, high, strength=1.6, seed=0.0, lean=0.0):
        up = (self.y - at[1]) / high
        side = (self.x - at[0] - lean * up) / wide
        lick = cloud(side * 1.6 + seed + 20, (self.y * 2.1 / high - 0.9 * np.abs(side)) + seed + 20)
        body = 1 - np.abs(side + (lick - 0.5) * 1.1 * np.clip(up, 0, 1)) - np.clip(up, 0, 2) ** 1.2 * (0.35 + 1.25 * lick) - smooth(0, -0.45, up) * 1.2
        heat = np.clip(body * 2.2, 0, 1.3)
        self.add(strength * heat * (0.55 + 0.75 * lick), tone, 0.25)

    def smoke(self, tone, at, reach, share=0.75, seed=0.0, flat=1.0):
        d, a = self.polar(at, 0, flat)
        puff = cloud(self.x * 2.6 + seed + 30, self.y * 2.6 + seed + 30, 3)
        relief = cloud(self.x * 2.6 + seed + 30.2, self.y * 2.6 + seed + 29.8, 3)
        body = smooth(0.12, 0.6, puff * 1.35 + 0.35 - d / reach)
        lit = np.clip(0.6 + 2.6 * (puff - relief), 0.15, 1.5)
        self.cover(tone * lit[..., None], share * body)

    def disc(self, tone, at, radius, soft=0.012):
        d, _ = self.polar(at)
        self.cover(tone, 1 - smooth(radius - soft, radius + soft, d))

    def shaped(self, tone, outline, soft=0.012, share=1.0):
        inside, nearest = np.zeros(self.x.shape, bool), np.full(self.x.shape, np.inf)
        for p, q in zip(outline, outline[1:] + outline[:1]):
            crosses = (p[1] > self.y) != (q[1] > self.y)
            inside ^= crosses & (self.x < (q[0] - p[0]) * (self.y - p[1]) / (q[1] - p[1] + 1e-12) + p[0])
            way = np.subtract(q, p)
            t = np.clip(((self.x - p[0]) * way[0] + (self.y - p[1]) * way[1]) / (way @ way + 1e-12), 0, 1)
            nearest = np.minimum(nearest, np.hypot(self.x - p[0] - t * way[0], self.y - p[1] - t * way[1]))
        away = np.where(inside, -nearest, nearest)
        return away if tone is None else self.cover(tone, share * (1 - smooth(-soft, soft, away)))

    def finished(self, bloom=0.4, vignette=0.8, saturation=1.22):
        light = np.clip(self.light, 0, 12)
        bright = np.clip(light - 0.55, 0, 4)
        light = light + bloom * (0.6 * blurred(bright, 0.018 * self.size) + 0.5 * blurred(bright, 0.06 * self.size))
        d = np.maximum(np.abs(self.x), np.abs(self.y))
        light = light * (1 - vignette * smooth(0.62, 1.02, d))[..., None]
        shown = (light * (2.51 * light + 0.03)) / (light * (2.43 * light + 0.59) + 0.14)
        shown = np.clip(shown, 0, 1) ** (1 / 2.2)
        painted = 0.55 * brushed(shown, self.size // 100) + 0.45 * brushed(shown, self.size // 200)
        painted = painted + 0.7 * (painted - blurred(painted, 0.006 * self.size))
        grey = (painted @ LUMA)[..., None]
        painted = grey + saturation * (painted - grey)
        painted = painted + 0.22 * (painted - 0.5) * (1 - np.abs(2 * np.clip(painted, 0, 1) - 1))
        return np.clip(painted, 0, 1)
