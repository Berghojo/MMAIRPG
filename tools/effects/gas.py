"""A small gas solver: velocity, smoke and heat on a cube, projected with a Fourier transform.

Runs offline on the processor and is repeatable: every take starts from its own fixed seed."""
import math

import torch
import torch.nn.functional as F


def smooth_noise(n, cells, generator):
    """Soft random values in 0..1 with about `cells` bumps along each edge."""
    coarse = torch.rand((1, 1, cells, cells, cells), generator=generator)
    return F.interpolate(coarse, size=(n, n, n), mode="trilinear", align_corners=True)[0, 0]


def layered_noise(n, cells, octaves, generator):
    total, share, weight = torch.zeros((n, n, n)), 1.0, 0.0
    for octave in range(octaves):
        total += share * smooth_noise(n, min(cells * 2 ** octave, n), generator)
        weight += share
        share *= 0.55
    return total / weight


class Gas:
    """Axes of every field are z (depth), y (height), x (width), each running from -1 to 1."""

    def __init__(self, n, seed):
        self.n = n
        self.generator = torch.Generator().manual_seed(seed)
        axis = (torch.arange(n) + 0.5) / n * 2 - 1
        self.z, self.y, self.x = torch.meshgrid(axis, axis, axis, indexing="ij")
        self.home = torch.stack((self.x, self.y, self.z), -1)[None]
        self.velocity = torch.zeros((3, n, n, n))
        self.smoke = torch.zeros((n, n, n))
        self.heat = torch.zeros((n, n, n))
        waves = torch.fft.fftfreq(n) * math.pi * n
        half = torch.fft.rfftfreq(n) * math.pi * n
        self.kz, self.ky, self.kx = torch.meshgrid(waves, waves, half, indexing="ij")
        self.k2 = self.kx ** 2 + self.ky ** 2 + self.kz ** 2
        self.k2[0, 0, 0] = 1
        self.soft = torch.exp(-(self.k2.sqrt() / (0.72 * math.pi * n / 2)) ** 6)
        edge = torch.maximum(torch.maximum(self.x.abs(), self.y.abs()), self.z.abs())
        self.calm = 1 - torch.clamp((edge - 0.86) / 0.14, 0, 1) ** 2

    def noise(self, cells, octaves=3):
        return layered_noise(self.n, cells, octaves, self.generator)

    def carried(self, fields, step):
        """MacCormack advection: once back, once forth, and half of the error taken off again."""
        shift = torch.stack((self.velocity[0], self.velocity[1], self.velocity[2]), -1)[None] * step
        back = self._sampled(fields, self.home - shift)
        forth = self._sampled(back, self.home + shift)
        better = back + 0.5 * (fields - forth)
        roof = F.max_pool3d(fields[None], 3, 1, 1)[0]
        floor = -F.max_pool3d(-fields[None], 3, 1, 1)[0]
        low, high = self._sampled(floor, self.home - shift), self._sampled(roof, self.home - shift)
        return torch.minimum(torch.maximum(better, low), high)

    @staticmethod
    def _sampled(fields, places):
        return F.grid_sample(fields[None], places, mode="bilinear", padding_mode="border", align_corners=False)[0]

    def project(self, swelling=None):
        """Takes out all divergence except `swelling` (growth of volume per second), which lets hot gas expand."""
        u, v, w = (torch.fft.rfftn(part) for part in self.velocity)
        divergence = 1j * (self.kx * u + self.ky * v + self.kz * w)
        if swelling is not None:
            divergence = divergence - torch.fft.rfftn(swelling)
        pressure = divergence / self.k2
        size = (self.n,) * 3
        self.velocity = torch.stack([torch.fft.irfftn((part + 1j * k * pressure) * self.soft, s=size) for part, k in ((u, self.kx), (v, self.ky), (w, self.kz))])

    def curl(self):
        def along(field, axis):
            return (torch.roll(field, -1, axis) - torch.roll(field, 1, axis)) * 0.5
        u, v, w = self.velocity
        return torch.stack((along(w, 1) - along(v, 0), along(u, 0) - along(w, 2), along(v, 2) - along(u, 1)))

    def curled(self, strength):
        """Vorticity confinement: gives back the small whirls that the grid swallows."""
        spin = self.curl()
        size = spin.norm(dim=0)
        slope = torch.stack([(torch.roll(size, -1, axis) - torch.roll(size, 1, axis)) * 0.5 for axis in (2, 1, 0)])
        slope = slope / (slope.norm(dim=0) + 1e-5)
        self.velocity += strength * torch.cross(slope, spin, dim=0)

    def step(self, seconds, rise=0.0, weight=0.0, whirl=0.05, cooling=0.6, thinning=0.1, drag=0.0, swelling=None):
        self.velocity = self.carried(self.velocity, seconds)
        self.smoke, self.heat = self.carried(torch.stack((self.smoke, self.heat)), seconds)
        self.velocity[1] += seconds * (rise * self.heat - weight * self.smoke)
        self.curled(whirl)
        self.project(swelling)
        self.velocity *= self.calm * math.exp(-drag * seconds)
        self.heat = torch.clamp(self.heat - seconds * cooling * (0.25 + self.heat), min=0) * self.calm
        self.smoke = self.smoke * math.exp(-thinning * seconds) * self.calm


def photographed(smoke, heat, size, thickness=9.0, glow_through=0.6, from_above=False):
    """Red = light from the right, green = light from above, blue = own glow, alpha = how much it covers."""
    if from_above:
        smoke, heat = smoke.permute(1, 0, 2).flip(0), heat.permute(1, 0, 2).flip(0)
    n = smoke.shape[0]
    cell = 2.0 / n
    dense = smoke * thickness * cell
    seen = torch.exp(-(torch.cumsum(dense, 0) - dense * 0.5))
    shade_right = torch.exp(-0.75 * (torch.cumsum(dense.flip(2), 2).flip(2) - dense * 0.5))
    shade_above = torch.exp(-0.75 * (torch.cumsum(dense.flip(1), 1).flip(1) - dense * 0.5))
    share = seen * (1 - torch.exp(-dense))
    cover = share.sum(0)
    right, above = (share * shade_right).sum(0) / (cover + 1e-4), (share * shade_above).sum(0) / (cover + 1e-4)
    glow = (heat ** 1.5 * (glow_through * seen + (1 - glow_through) * share / cell)).sum(0) * cell
    picture = torch.stack((right, above, glow, cover))[None].flip(2)
    return F.interpolate(picture, size=(size, size), mode="bicubic", align_corners=False)[0].clamp(min=0)
