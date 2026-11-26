# Approximate normal + specular maps from a diffuse-only texture (Mixamo "Ganfaul" ships no others).
# The classic "maps from a photo" trick (CrazyBump / Materialize / Substance "B2M" style), done by hand:
#   height  = brightness, with the large painted shading removed (high-pass), lightly smoothed
#   normal  = the height's slope (Sobel), OpenGL convention (green = up, like the Mixamo maps)
#   specular = "how metal-like": grey (unsaturated) and mid-bright = metal; colourful or dark = cloth / skin / leather
# Limits: painted light becomes fake bumps; grey non-metals (white hair) read as metal -> hand-picked UV boxes below.
# usage: python gen_fighter_maps.py <diffuse.png> <out folder> [normal strength]
import sys, os
import numpy as np
from PIL import Image, ImageFilter

src, out = sys.argv[1], sys.argv[2]
strength = float(sys.argv[3]) if len(sys.argv) > 3 else 6.0
os.makedirs(out, exist_ok=True)

img = Image.open(src).convert("RGB")
W, H = img.size
rgb = np.asarray(img).astype(np.float32) / 255.0
lin = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + 0.055) / 1.055) ** 2.4)   # sRGB -> linear
luma = lin @ np.array([0.2126, 0.7152, 0.0722], np.float32)

# islands: the atlas background is near-black; no bumps there, and none ACROSS an island's edge
island = (rgb.max(axis=2) > 0.035).astype(np.float32)
island_img = Image.fromarray((island * 255).astype(np.uint8))
inner = np.asarray(island_img.filter(ImageFilter.MinFilter(9))).astype(np.float32) / 255.0  # eroded: keep 4 px off the edge


def box1d(a, r, axis):
    # running-sum box filter of half-width r along one axis (edges clamped)
    r = max(1, int(round(r)))
    pad = [(0, 0)] * a.ndim
    pad[axis] = (r + 1, r)
    c = np.cumsum(np.pad(a, pad, mode="edge"), axis=axis)
    n = a.shape[axis]
    hi = np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis=axis)
    lo = np.take(c, np.arange(0, n), axis=axis)
    return (hi - lo) / (2 * r + 1)


def blur(a, r):
    # three box passes per axis ~ a gaussian (central limit), float precision kept
    s = max(1.0, r * 0.6)
    for _ in range(3):
        a = box1d(box1d(a, s, 0), s, 1)
    return a


# height: perceptual brightness (gamma-ish) minus its wide blur = small detail only (seams, rivets, folds)
h = np.sqrt(np.clip(luma, 0, 1))
h = h - blur(h, 24)
h = blur(h * 0.5 + 0.5, 1.2) * 2.0 - 1.0
h *= inner

# slope -> normal. Rows go DOWN the image; OpenGL green = up the image -> y = +d(height)/d(row)
gx = np.zeros_like(h); gy = np.zeros_like(h)
gx[:, 1:-1] = (h[:, 2:] - h[:, :-2]) * 0.5
gy[1:-1, :] = (h[2:, :] - h[:-2, :]) * 0.5
nx, ny, nz = -gx * strength, gy * strength, np.ones_like(h)
inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
normal = np.stack([nx * inv, ny * inv, nz * inv], axis=2)
Image.fromarray(((normal * 0.5 + 0.5) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, "fighter_normal.png"))

# specular: metal-ness from colour. saturation = (max-min)/max
mx = rgb.max(axis=2); mn = rgb.min(axis=2)
sat = (mx - mn) / np.maximum(mx, 1e-4)
def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t)
metal = smooth(0.22, 0.08, sat) * smooth(0.10, 0.35, mx)
# hand-picked UV boxes (fractions of the atlas) that are grey but NOT metal: hair strands, the grey half of the face
for (x0, y0, x1, y1) in [(0.64, 0.0, 0.83, 0.17), (0.36, 0.0, 0.47, 0.12), (0.0, 0.0, 0.20, 0.30)]:
    metal[int(y0 * H):int(y1 * H), int(x0 * W):int(x1 * W)] = 0.0
metal = blur(metal, 1.5) * island
# F0 colour: metal reflects its own (desaturated) colour brightly; everything else ~0.04 (sRGB ~0.22)
dielectric = 0.04
f0 = dielectric * (1 - metal)[..., None] + (0.55 + 0.4 * lin) * metal[..., None]
f0_srgb = np.where(f0 <= 0.0031308, f0 * 12.92, 1.055 * np.power(f0, 1 / 2.4) - 0.055)
Image.fromarray((np.clip(f0_srgb, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, "fighter_specular.png"))

prev = Image.new("RGB", (1536, 512))
for i, p in enumerate([src, os.path.join(out, "fighter_normal.png"), os.path.join(out, "fighter_specular.png")]):
    prev.paste(Image.open(p).convert("RGB").resize((512, 512)), (i * 512, 0))
prev.save(os.path.join(out, "preview_maps.png"))
print("ok", W, H, "metal share %.2f" % float(metal.mean()))
