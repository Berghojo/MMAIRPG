"""The takes of the effect flipbooks. Each returns FRAMES pictures (right light, top light, glow, cover)."""
import math

import torch
import torch.nn.functional as F

from gas import Gas, photographed

FRAMES = 48


def closer(picture, zoom):
    """The middle of a picture enlarged, so that a cloud that never reaches the walls still fills its frame."""
    size = picture.shape[-1]
    inner = int(round(size / zoom))
    begin = (size - inner) // 2
    return F.interpolate(picture[None, :, begin:begin + inner, begin:begin + inner], size=(size, size), mode="bicubic", align_corners=False)[0].clamp(min=0)


def fireball(n, size):
    """Several charges going off at once: fire bursts through a torn skin of soot, rolls up and cools to black smoke."""
    gas = Gas(n, 23)
    dice = torch.Generator().manual_seed(29)
    seed = torch.zeros_like(gas.x)
    for core in range(7):
        place = (torch.rand(3, generator=dice) - 0.5) * (0.0 if core == 0 else 0.62) - torch.tensor([0.0, 0.16, 0.0])
        away = torch.sqrt((gas.x - place[0]) ** 2 + (gas.y - place[1]) ** 2 + (gas.z - place[2]) ** 2)
        seed = torch.maximum(seed, torch.clamp(((0.17 if core == 0 else 0.11) - away) * 16, 0, 1))
    seed = seed * torch.clamp((gas.noise(11, 3) - 0.3) * 3.2, 0, 1)
    gas.smoke, gas.heat = seed * 1.0, seed * (1.2 + 2.6 * gas.noise(9, 3))
    radius = torch.sqrt(gas.x ** 2 + gas.y ** 2 + gas.z ** 2)
    uneven = torch.clamp((gas.noise(8, 4) - 0.32) * 4.5, 0, 2.4)
    gas.velocity = torch.stack([gas.noise(9, 3) - 0.5 for _ in range(3)]) * 9 * (radius < 0.45)
    pictures = []
    for frame in range(FRAMES):
        age = frame / FRAMES
        for _ in range(2):
            hot = torch.clamp(gas.heat, 0, 1)
            shoves = torch.stack([gas.noise(14, 2) - 0.5 for _ in range(3)])
            gas.velocity += shoves * 3.4 * math.exp(-age * 3) * torch.clamp(gas.smoke * 3, 0, 1)
            gas.step(0.018, rise=0.7, whirl=0.17, cooling=0.9 + 2.0 * age, thinning=0.1 + 2.6 * age, drag=1.9, swelling=hot * 33 * math.exp(-age * 15) * uneven)
            gas.smoke += 0.035 * torch.clamp(gas.heat, 0, 1.2)
        pictures.append(closer(photographed(gas.smoke, gas.heat, size, thickness=17, glow_through=0.12), 1.04))
    return pictures


def puff(n, size):
    """Cold smoke or dust, kicked up once and rolling out."""
    gas = Gas(n, 37)
    radius = torch.sqrt(gas.x ** 2 + gas.y ** 2 + gas.z ** 2)
    lumps = gas.noise(5, 4)
    seed = torch.clamp((0.26 + 0.42 * (lumps - 0.38) - radius) * 9, 0, 1)
    gas.smoke = seed
    gas.velocity = torch.stack([gas.noise(5, 3) - 0.5 for _ in range(3)]) * 4.5 * (radius < 0.5)
    pictures = []
    for frame in range(FRAMES):
        for _ in range(2):
            age = frame / FRAMES
            gas.step(0.02, weight=-0.25, whirl=0.07, thinning=0.1 + 1.9 * age, drag=1.5, swelling=torch.clamp(gas.smoke, 0, 1) * 15 * math.exp(-age * 10))
        pictures.append(photographed(gas.smoke, gas.heat, size, thickness=9))
    return pictures


def flame(n, size):
    """A steady, broad fire that loops: its end is faded over its beginning."""
    gas = Gas(n, 41)
    bed = torch.exp(-((gas.x * 1.7) ** 4 + (gas.z * 2.6) ** 4) * 1.6 - ((gas.y + 0.80) * 10) ** 2)
    warm_up, blend = 36, 12
    height = ((gas.y + 0.8) / 1.5).clamp(0, 1)
    pictures = []
    for frame in range(warm_up + FRAMES + blend):
        for _ in range(2):
            feed = bed * torch.clamp((gas.noise(8, 3) - 0.40) * 5, 0, 1)
            gas.heat = torch.maximum(gas.heat, feed * 2.0)
            gas.smoke = torch.maximum(gas.smoke, feed * 0.2)
            shoves = torch.stack([gas.noise(8, 2) - 0.5 for _ in range(3)])
            gas.velocity += shoves * 0.9 * (gas.heat > 0.05)
            gas.step(0.016, rise=6.0, whirl=0.12, cooling=1.5, thinning=2.4, drag=1.4)
            gas.heat *= 1 - 0.10 * height
        if frame >= warm_up:
            pictures.append(photographed(gas.smoke, gas.heat, size, thickness=5))
    for k in range(blend):
        share = (k + 1) / (blend + 1)
        pictures[k] = pictures[k] * share + pictures[FRAMES + k] * (1 - share)
    return pictures[:FRAMES]


def energy(n, size):
    """Glowing threads of force torn apart by whirls; hardly any smoke. Coloured by the element in the shader."""
    gas = Gas(n, 53)
    radius = torch.sqrt(gas.x ** 2 + gas.y ** 2 + gas.z ** 2)
    lumps = gas.noise(9, 4)
    shell = torch.exp(-((radius - 0.2) * 13) ** 2) * torch.clamp((lumps - 0.42) * 7, 0, 1)
    gas.heat, gas.smoke = shell * 2.6, shell * 0.6
    turn = 5.5 * torch.exp(-radius ** 2 * 9)
    gas.velocity = torch.stack([gas.noise(8, 3) - 0.5 for _ in range(3)]) * 7 * (radius < 0.5)
    gas.velocity[0] -= gas.y * turn * 2
    gas.velocity[1] += gas.x * turn * 2
    pictures = []
    for frame in range(FRAMES):
        for _ in range(2):
            age = frame / FRAMES
            gas.step(0.018, whirl=0.09, cooling=0.3 + 1.7 * age, thinning=0.3 + 2 * age, drag=1.2, swelling=58 * math.exp(-age * 12) * torch.exp(-radius ** 2 * 22))
        pictures.append(photographed(gas.smoke, gas.heat, size, thickness=6, glow_through=1.0))
    return pictures


def shock(n, size):
    """Dust driven outwards over the floor, seen from above."""
    gas = Gas(n, 67)
    ring = torch.sqrt(gas.x ** 2 + gas.z ** 2)
    angle_lumps = gas.noise(10, 4)
    low = torch.exp(-((gas.y + 0.1) * 9) ** 2)
    gas.smoke = torch.exp(-((ring - 0.17) * 15) ** 2) * low * (0.3 + 1.6 * angle_lumps)
    gas.heat = gas.smoke * 1.2
    push = torch.exp(-((ring - 0.17) * 6) ** 2) * low * (0.2 + 1.7 * angle_lumps)
    gas.velocity = torch.stack([gas.noise(9, 3) - 0.5 for _ in range(3)]) * 5 * (ring < 0.4) * low
    gas.velocity[0] += gas.x / (ring + 0.05) * push * 5
    gas.velocity[2] += gas.z / (ring + 0.05) * push * 5
    pictures = []
    for frame in range(FRAMES):
        for _ in range(2):
            age = frame / FRAMES
            gas.step(0.018, whirl=0.09, cooling=0.6 + 1.8 * age, thinning=0.1 + 3.4 * age, drag=1.3, swelling=22 * math.exp(-age * 9) * torch.exp(-(ring ** 2 + (gas.y + 0.1) ** 2) * 30))
        pictures.append(photographed(gas.smoke, gas.heat, size, thickness=15, from_above=True))
    return pictures


def dotted(size, x, y, light, wide):
    """Draws soft dots; places run from -1 to 1 with y upwards."""
    canvas = torch.zeros((size, size))
    px, py = (x + 1) * 0.5 * size, (1 - y) * 0.5 * size
    reach = int(math.ceil(float(wide.max()) * 2.2))
    for dy in range(-reach, reach + 1):
        for dx in range(-reach, reach + 1):
            cx, cy = torch.floor(px) + dx, torch.floor(py) + dy
            inside = (cx >= 0) & (cx < size) & (cy >= 0) & (cy < size)
            near = torch.exp(-((cx + 0.5 - px) ** 2 + (cy + 0.5 - py) ** 2) / (wide ** 2))
            canvas.index_put_((cy[inside].long(), cx[inside].long()), (light * near)[inside], accumulate=True)
    return canvas


def blurred(picture, radius):
    span = int(radius * 3)
    line = torch.exp(-torch.arange(-span, span + 1) ** 2 / (2.0 * radius ** 2))
    line = (line / line.sum())[None, None]
    padded = F.conv2d(picture[None, None], line[:, :, None], padding=(0, span))
    return F.conv2d(padded, line[:, :, :, None], padding=(span, 0))[0, 0]


def splash(_, size):
    """Water thrown up as a crown: a torn sheet with a ragged rim, and drops that fly on by themselves."""
    dice = torch.Generator().manual_seed(71)
    sheet, drops, big = 60000, 520, size * 2

    def own(count):
        return torch.rand(count, generator=dice)

    around = torch.cat((own(sheet), own(drops))) * 2 * math.pi
    height = sum(share * torch.sin(around * waves + phase) for waves, phase, share in ((3, 0.4, 0.30), (7, 2.1, 0.30), (13, 4.0, 0.24), (23, 1.2, 0.16), (41, 5.1, 0.10)))
    tall = 0.62 + 0.42 * height
    along = torch.cat((own(sheet) ** 0.75, 0.95 + 0.5 * own(drops)))
    speed = tall.clamp(min=0.12) * along
    lean = 0.34 + 0.4 * along + 0.10 * torch.sin(around * 5 + 1)
    out = speed * lean + torch.cat((0.012 * torch.randn(sheet, generator=dice), 0.12 * torch.randn(drops, generator=dice)))
    climb = 1.75 * speed + torch.cat((0.02 * torch.randn(sheet, generator=dice), 0.16 * torch.randn(drops, generator=dice)))
    grain = torch.cat((1.3 + 0.9 * own(sheet), 1.5 + 3.6 * own(drops) ** 3)) * big / 512
    power = torch.cat((torch.full((sheet,), 0.34), torch.full((drops,), 1.6)))
    pictures = []
    for frame in range(FRAMES):
        t = (frame + 1) / FRAMES * 1.3
        flown = 0.10 + out * t * 1.35
        x, depth = flown * torch.sin(around), flown * torch.cos(around)
        y = -0.74 + climb * t - 1.3 * t * t + depth * 0.16
        alive = (y > -0.80 + depth * 0.16).float()
        near = 0.65 + 0.35 * (depth / 0.5).clamp(-1, 1)
        tearing = 1 + 0.9 * torch.sin(around * 31 + along * 17) * torch.sin(along * 23 + around * 11) * min(t * 1.4, 1)
        body = blurred(dotted(big, x, y, alive * power * near * tearing.clamp(min=0), grain), 1.3 * big / 512)
        skin = 1 - torch.exp(-(body - 0.12).clamp(min=0) * 2.2)
        relief = blurred(torch.sqrt(body.clamp(min=0) + 0.02), 1.2 * big / 512)
        slope_x = torch.roll(relief, 1, 1) - torch.roll(relief, -1, 1)
        slope_y = torch.roll(relief, -1, 0) - torch.roll(relief, 1, 0)
        length = torch.sqrt(slope_x ** 2 + slope_y ** 2 + 0.03)
        right, above = 0.5 + 0.5 * slope_x / length, 0.5 + 0.5 * slope_y / length
        shine = torch.clamp((0.55 * slope_x + 0.83 * slope_y) / length - 0.55, 0, 1) ** 1.6 * 3 * skin
        fade = 1 - max(0.0, (frame / FRAMES - 0.65) / 0.35) ** 2
        picture = torch.stack((right, above, shine * fade, skin * fade))[None]
        pictures.append(F.avg_pool2d(picture, 2)[0])
    return pictures


def sparks(_, size):
    """Glowing splinters flung out, dragged by the air and pulled down, drawn with their own motion blur."""
    dice = torch.Generator().manual_seed(83)
    count = 240
    way = torch.rand(count, generator=dice) * 2 * math.pi
    pick = torch.rand(count, generator=dice)
    speed = 0.35 + 2.0 * pick ** 1.6
    life = 0.45 + 0.75 * torch.rand(count, generator=dice)
    flatness = 0.35 + 0.65 * torch.rand(count, generator=dice)
    pictures = []

    def place(t):
        run = speed * (1 - torch.exp(-3.4 * t)) / 1.9
        return torch.cos(way) * run * flatness, torch.sin(way) * run - 0.38 * t * t

    for frame in range(FRAMES):
        t = frame / FRAMES
        picture = torch.zeros((size, size))
        for k in range(26):
            back = max(t - 0.075 * (1 - 0.55 * t) * k / 26, 0.0)
            x, y = place(torch.tensor(back))
            left = torch.clamp(1 - t / life, 0, 1)
            flicker = 0.7 + 0.3 * torch.sin(way * 40 + t * 50)
            picture += dotted(size, x, y, left ** 0.7 * flicker * (1 - k / 26) * 0.5, 0.7 + 0.9 * (1 - pick) * left)
        halo = blurred(picture, size / 64)
        glow = picture + 0.9 * halo
        flash = math.exp(-t * 26)
        axis = (torch.arange(size) + 0.5) / size * 2 - 1
        glow = glow + flash * 1.6 * torch.exp(-(axis[None] ** 2 + axis[:, None] ** 2) * 70)
        pictures.append(torch.stack((torch.ones_like(glow), torch.ones_like(glow), glow, torch.clamp(glow * 0.3, 0, 1))))
    return pictures


def branched(dice, start, end, roughness, light, lines, depth=0):
    """Midpoint displacement with side branches that grow thinner."""
    points = [start, end]
    offset = roughness * math.dist(start, end)
    while math.dist(points[0], points[1]) > 0.018:
        finer = [points[0]]
        for a, b in zip(points, points[1:]):
            length = math.dist(a, b) or 1e-6
            off = offset * (float(torch.rand(1, generator=dice)) - 0.5) * 2
            finer += [((a[0] + b[0]) / 2 - (b[1] - a[1]) / length * off, (a[1] + b[1]) / 2 + (b[0] - a[0]) / length * off), b]
        points = finer
        offset *= 0.53
    lines.append((points, light))
    if depth >= 3:
        return
    for k in range(4, len(points) - 4, 4):
        if float(torch.rand(1, generator=dice)) > (0.17 if depth == 0 else 0.1):
            continue
        a, b = points[k], points[min(k + 4, len(points) - 1)]
        turn = (0.35 + 0.6 * float(torch.rand(1, generator=dice))) * (1 if float(torch.rand(1, generator=dice)) > 0.5 else -1)
        heading = math.atan2(b[1] - a[1], b[0] - a[0]) + turn
        reach = math.dist(start, end) * (0.12 + 0.26 * float(torch.rand(1, generator=dice)))
        branched(dice, a, (a[0] + math.cos(heading) * reach, a[1] + math.sin(heading) * reach), roughness, light * 0.45, lines, depth + 1)


def drawn_lightning(lines, size):
    x, y, light, wide = [], [], [], []
    for points, power in lines:
        for k, (a, b) in enumerate(zip(points, points[1:])):
            steps = max(int(math.dist(a, b) * size), 1)
            taper = 1 - 0.75 * k / len(points) if power < 1 else 1
            for s in range(steps):
                x.append(a[0] + (b[0] - a[0]) * s / steps), y.append(a[1] + (b[1] - a[1]) * s / steps)
                light.append(power * taper), wide.append(0.6 + 0.65 * power * taper)
    fine = torch.clamp(dotted(size, torch.tensor(x), torch.tensor(y), torch.tensor(light), torch.tensor(wide) * size / 256), 0, 1.8)
    return fine + 1.3 * blurred(fine, size / 90) + 1.5 * blurred(fine, size / 22)


def lightning_picture(glow):
    return torch.stack((torch.ones_like(glow), torch.ones_like(glow), glow, torch.clamp(glow * 0.2, 0, 1)))


def bolt(_, size):
    """Single strokes from bottom to top; every frame is another stroke."""
    pictures = []
    for frame in range(FRAMES):
        dice, lines = torch.Generator().manual_seed(900 + frame), []
        branched(dice, (0.0, -1.0), (0.0, 1.0), 0.17, 1.0, lines)
        pictures.append(lightning_picture(drawn_lightning(lines, size)))
    return pictures


def discharge(_, size):
    """Lightning leaping out of one point: a new set of arms every fourth frame, fading in between."""
    pictures, glow = [], None
    for frame in range(FRAMES):
        if frame % 4 == 0:
            dice, lines = torch.Generator().manual_seed(1700 + frame), []
            arms = 7
            for arm in range(arms):
                heading = (arm + 0.8 * float(torch.rand(1, generator=dice))) / arms * 2 * math.pi
                reach = 0.45 + 0.42 * float(torch.rand(1, generator=dice))
                branched(dice, (0.0, 0.0), (math.cos(heading) * reach, math.sin(heading) * reach), 0.16, 0.8, lines, 1)
            glow = drawn_lightning(lines, size)
        age = frame / FRAMES
        left = (1 - age) ** 0.8 * (1 - 0.2 * (frame % 4))
        axis = (torch.arange(size) + 0.5) / size * 2 - 1
        heart = 1.8 * math.exp(-age * 14) * torch.exp(-(axis[None] ** 2 + axis[:, None] ** 2) * 30)
        pictures.append(lightning_picture(glow * left + heart))
    return pictures


def wisps(_, size):
    """Streaks of force drawn out along x and tiling in x: what ribbons, cuts and streams are made of."""
    n, tall = 512, 512
    dice = torch.Generator().manual_seed(97)
    axis_x, axis_y = torch.arange(n) / n, (torch.arange(tall) + 0.5) / tall * 2 - 1
    y, x = torch.meshgrid(axis_y, axis_x, indexing="ij")

    def tiled(columns, rows, own):
        coarse = torch.rand((1, 1, rows, columns), generator=own)
        coarse = torch.cat((coarse, coarse[..., :1]), -1)
        grid = torch.stack((x * 2 - 1, y), -1)[None]
        soft = F.interpolate(coarse, scale_factor=8, mode="bicubic", align_corners=True)
        return F.grid_sample(soft, grid, mode="bicubic", align_corners=True)[0, 0]

    bend = [tiled(4, 5, dice) - 0.5 for _ in range(4)]
    layers = [(tiled(3, 34, dice), tiled(5, 60, dice), tiled(9, 14, dice)) for _ in range(2)]
    pictures = []

    def sample(field, dx, dy):
        gx = torch.remainder(x + dx, 1.0) * 2 - 1
        return F.grid_sample(torch.cat((field, field[:, :1]), 1)[None, None], torch.stack((gx, (y + dy).clamp(-1, 1)), -1)[None], mode="bilinear", padding_mode="border", align_corners=True)[0, 0]

    for frame in range(FRAMES):
        turn = frame / FRAMES * 2 * math.pi
        sway_y = 0.32 * (bend[0] * math.cos(turn) + bend[1] * math.sin(turn))
        sway_x = 0.12 * (bend[2] * math.cos(turn) + bend[3] * math.sin(turn))
        glow = torch.zeros((tall, n))
        for k, (broad, fine, gaps) in enumerate(layers):
            a, b, c = (sample(field, sway_x + 0.37 * k, sway_y * (1 + 0.4 * k)) for field in (broad, fine, gaps))
            crest = torch.clamp(1 - torch.abs(a - 0.5) * 7.5, 0, 1) ** 2.2
            hair = torch.clamp(1 - torch.abs(b - 0.5) * 9, 0, 1) ** 2
            glow += (crest + 0.45 * hair) * torch.clamp((c - 0.28) * 2.2, 0, 1)
        window = (1 - y ** 2).clamp(min=0) ** 1.6
        glow = (glow + 0.5 * blurred(glow, 5)) * window * 0.8
        cover = torch.clamp(blurred(glow, 4) * 0.8, 0, 1)
        picture = torch.stack((torch.ones_like(glow) * 0.5, 0.5 + 0.5 * y, glow, cover))[None]
        pictures.append(F.interpolate(picture, size=(size, size), mode="area")[0])
    return pictures


TAKES = {"fireball": fireball, "puff": puff, "flame": flame, "energy": energy, "shock": shock,
         "splash": splash, "sparks": sparks, "bolt": bolt, "discharge": discharge, "wisps": wisps}
