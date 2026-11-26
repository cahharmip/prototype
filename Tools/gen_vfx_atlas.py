"""VFX: makes the particle texture atlas the game had no art for (offline, deterministic: fixed seed).

One 2048 x 2048 RGBA PNG (Game/Assets/Vfx/vfx_atlas.png) + vfx_atlas.json (where each sheet is, its grid).
Every cell is a MASK: RGB = detail / heat (0..1, defined everywhere so filtering never pulls in black = no dark
halos), A = coverage. Colour comes from the effect's colour-over-life curve in the game, so one sheet serves a
white flash, a red flash and a blue parry flash. Loaded as LINEAR data (not sRGB).
Content fades to 0 at least `GUTTER` px before each cell edge: mips (the sampler stops at mip 3) and bilinear
filtering never bleed one frame into the next.

  fire   8x8 x 128 px  looping (the noise scrolls through one period over the 64 frames)
  smoke  8x8 x 128 px  one puff over its life: billows out, then thins and breaks up
  ring   4x4 x 128 px  shock ring: grows, thins, breaks up
  wind   4x4 x 128 px  air streaks sliding along +x (axis-aligned quads stretch them along the strike)
  flash  2x2 x 256 px  4 impact stars (random rays), one per cell
  glow   1x1 x 256 px  soft round glow
Run: python Tools/gen_vfx_atlas.py   Placeholder art: swap for real sheets later, same layout (or edit the json).
"""
import json, os
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = os.path.join(ROOT, "Game", "Assets", "Vfx")
SIZE = 2048
GUTTER = 4
rng = np.random.default_rng(11)


def periodic_noise(h, w, scale, octaves=4, seed_shift=0):
    """fBm that tiles in both directions (each octave = blurred periodic white noise)."""
    out = np.zeros((h, w))
    amp, total = 1.0, 0.0
    for o in range(octaves):
        g = rng.standard_normal((h, w))
        g = gaussian_filter(g, sigma=scale / (2 ** o), mode="wrap")
        g = (g - g.mean()) / (g.std() + 1e-9)
        out += g * amp
        total += amp
        amp *= 0.5
    out /= total
    return (out - out.min()) / (out.max() - out.min())


def cell_grid(n):
    y, x = np.mgrid[0:n, 0:n].astype(np.float64)
    return (x + 0.5) / n * 2 - 1, (y + 0.5) / n * 2 - 1  # -1..1, y down


def edge_fade(n):
    """1 inside, 0 within GUTTER px of the edge (smooth): nothing reaches the neighbours."""
    d = np.minimum.reduce([np.arange(n)[None, :].repeat(n, 0), np.arange(n)[::-1][None, :].repeat(n, 0),
                           np.arange(n)[:, None].repeat(n, 1), np.arange(n)[::-1][:, None].repeat(n, 1)]).astype(float)
    return np.clip((d - GUTTER) / (GUTTER * 2), 0, 1)


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def fire_frames(n=128, frames=64):
    period = n * 2
    noise = periodic_noise(period, n, scale=10, octaves=4)
    x, y = cell_grid(n)
    up = (1 - y) * 0.5                        # 0 bottom .. 1 top
    shape = np.clip(1 - np.abs(x) / (0.95 - 0.55 * up), 0, 1) ** 0.7 * smooth((1 - up) * 2.2) * smooth(up * 10)
    out = []
    for f in range(frames):
        off = f * period / frames                # one period over the loop: frame 64 == frame 0
        rows = (np.arange(n)[:, None] + off) % period
        cols = np.arange(n)[None, :] + 0.0
        sample = map_coordinates(noise, [rows.repeat(n, 1), cols.repeat(n, 0)], order=1, mode="wrap")
        heat = np.clip(shape * (0.5 + 1.0 * sample) - up * 0.35, 0, 1)
        alpha = smooth(heat * 2.2) * edge_fade(n)
        out.append((np.clip(heat * 1.4, 0, 1), alpha))
    return out


def smoke_frames(n=128, frames=64):
    noise = periodic_noise(n, n, scale=9, octaves=5)
    noise2 = periodic_noise(n, n, scale=5, octaves=3)
    x, y = cell_grid(n)
    out = []
    for f in range(frames):
        t = f / (frames - 1)
        r = np.sqrt(x * x + y * y) / (0.6 + 0.32 * smooth(t * 1.5))
        puff = np.clip(1 - r, 0, 1) ** 0.8
        n_t = np.roll(noise, int(t * 12), axis=0) * 0.7 + noise2 * 0.3
        density = np.clip(puff * (0.6 + 0.8 * n_t) - t * 0.55, 0, 1)
        alpha = smooth(density * 2.0) * edge_fade(n)
        out.append((np.clip(0.55 + 0.45 * n_t, 0, 1), alpha))
    return out


def ring_frames(n=128, frames=16):
    x, y = cell_grid(n)
    r = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x)
    breakup = periodic_noise(n, n, scale=6, octaves=3)
    out = []
    for f in range(frames):
        t = f / (frames - 1)
        radius = 0.15 + 0.72 * smooth(t * 1.2)
        width = 0.16 * (1 - t) + 0.025
        band = np.exp(-((r - radius) / width) ** 2)
        inner = np.exp(-((r - radius * 0.85) / (width * 2.5)) ** 2) * 0.35  # soft wash inside the edge
        rays = 0.75 + 0.25 * np.cos(ang * 9 + t * 2)
        a = np.clip((band + inner) * rays * (1 - t * 0.6) - breakup * t * 0.6, 0, 1)
        out.append((np.clip(0.7 + 0.3 * band, 0, 1), a * edge_fade(n)))
    return out


def wind_frames(n=128, frames=16):
    streak = gaussian_filter(rng.standard_normal((n, n * 2)), sigma=(1.2, 18), mode="wrap")
    streak = (streak - streak.min()) / (streak.max() - streak.min())
    x, y = cell_grid(n)
    out = []
    for f in range(frames):
        t = f / (frames - 1)
        s = np.roll(streak, int(t * n), axis=1)[:, :n]
        lines = np.clip((s - 0.55) * 4, 0, 1)
        taper = np.clip(1 - np.abs(y) / 0.8, 0, 1) * smooth((x + 1) * 2) * smooth((1 - x) * 1.5)
        a = lines * taper * (np.sin(np.pi * t) ** 0.6)
        out.append((np.clip(0.6 + 0.4 * lines, 0, 1), a * edge_fade(n)))
    return out


def flash_cells(n=256, variants=4):
    x, y = cell_grid(n)
    r = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x)
    out = []
    for v in range(variants):
        rays = np.zeros_like(r)
        for _ in range(7 + v * 2):
            a0 = rng.uniform(-np.pi, np.pi)
            w = rng.uniform(0.04, 0.12)
            length = rng.uniform(0.6, 0.95)
            d = np.angle(np.exp(1j * (ang - a0)))
            rays += np.exp(-(d / w) ** 2) * np.clip(1 - r / length, 0, 1) ** 1.5
        core = np.exp(-(r / 0.22) ** 2)
        a = np.clip(core + rays * 0.9, 0, 1)
        out.append((np.clip(0.75 + 0.25 * core, 0, 1), a * edge_fade(n)))
    return out


def glow_cell(n=256):
    x, y = cell_grid(n)
    r = np.sqrt(x * x + y * y)
    a = np.clip(1 - r, 0, 1) ** 2.2
    return [(np.ones_like(r), a * edge_fade(n))]


atlas = np.zeros((SIZE, SIZE, 4), dtype=np.float64)
meta = {"size": SIZE, "sheets": {}}


def place(name, cells, cell, cols, ox, oy, loop):
    rows = (len(cells) + cols - 1) // cols
    for i, (rgb, a) in enumerate(cells):
        cx, cy = ox + (i % cols) * cell, oy + (i // cols) * cell
        atlas[cy:cy + cell, cx:cx + cell, 0:3] = rgb[..., None]
        atlas[cy:cy + cell, cx:cx + cell, 3] = a
    meta["sheets"][name] = {"x": ox, "y": oy, "w": cols * cell, "h": rows * cell, "cols": cols, "rows": rows,
                            "frames": len(cells), "loop": loop}


place("fire", fire_frames(), 128, 8, 0, 0, True)
place("smoke", smoke_frames(), 128, 8, 1024, 0, False)
place("ring", ring_frames(), 128, 4, 0, 1024, False)
place("wind", wind_frames(), 128, 4, 512, 1024, False)
place("flash", flash_cells(), 256, 2, 1024, 1024, False)
place("glow", glow_cell(), 256, 1, 1536, 1024, False)

os.makedirs(OUT, exist_ok=True)
Image.fromarray((np.clip(atlas, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, "vfx_atlas.png"))
with open(os.path.join(OUT, "vfx_atlas.json"), "w") as f:
    json.dump(meta, f, indent=2)
# a preview on dark grey (the alpha as coverage), for a human to look at
prev = np.zeros((SIZE, SIZE, 3)) + 0.12
prev = prev * (1 - atlas[..., 3:4]) + atlas[..., 0:3] * atlas[..., 3:4]
Image.fromarray((prev * 255).astype(np.uint8)).resize((1024, 1024)).save(os.path.join(OUT, "vfx_atlas_preview.png"))
print("wrote vfx_atlas.png + json", list(meta["sheets"]))
