# Skin mask -> the specular map's ALPHA (1 = skin: the skin shading model applies, see BlinnPhongPixelShader).
# Derived from the diffuse, per model:
#   monster: the hide is low-saturation green / grey / dark; red leather, orange horn and wood, pale teeth / claws /
#            metal spikes are not skin
#   fighter: the face, ear and bare torso live in the top-left block of the atlas (both halves of the face: human
#            and demon); everything else (armour, cloth, leather, hair) is not skin
# usage: python add_skin_mask.py <diffuse.png> <specular in> <specular out (RGBA)> <monster|fighter>
import sys
import numpy as np
from PIL import Image

diffuse, spec_in, spec_out, mode = sys.argv[1:5]
rgb = np.asarray(Image.open(diffuse).convert("RGB")).astype(np.float32) / 255.0
spec = Image.open(spec_in).convert("RGB")
H, W = rgb.shape[:2]
if spec.size != (W, H):
    spec = spec.resize((W, H), Image.LANCZOS)


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def box_blur(a, r):
    k = 2 * r + 1
    p = np.pad(a, r, mode="edge")
    c = np.cumsum(np.cumsum(p, 0), 1)
    c = np.pad(c, ((1, 0), (1, 0)))
    return (c[k:, k:] - c[:-k, k:] - c[k:, :-k] + c[:-k, :-k]) / (k * k)


mx = rgb.max(axis=2); mn = rgb.min(axis=2)
sat = (mx - mn) / np.maximum(mx, 1e-4)
if mode == "monster":
    skin = smooth(0.55, 0.38, sat) * smooth(0.75, 0.55, mx)          # dull + not bright
    red = (rgb[..., 0] > rgb[..., 1] * 1.35) & (sat > 0.35)            # leather straps, horn, wood
    skin[red] = 0.0
else:
    skin = np.zeros((H, W), np.float32)
    x1, y1 = int(0.205 * W), int(0.56 * H)
    skin[:y1, :x1] = (mx[:y1, :x1] > 0.04).astype(np.float32)          # the face / torso block, not the black gaps
    skin *= smooth(0.85, 0.65, mx)                                      # not the bright gold / gem bits
skin = np.clip(box_blur(skin.astype(np.float64), 2), 0, 1)              # soft edges: no hard line on the model

out = np.dstack([np.asarray(spec), (skin * 255 + 0.5).astype(np.uint8)])
Image.fromarray(out.astype(np.uint8), "RGBA").save(spec_out)
Image.fromarray((skin * 255).astype(np.uint8)).resize((512, 512)).save(spec_out.replace(".png", "_skinmask_preview.png"))
print("ok", mode, "skin share %.2f" % float(skin.mean()))
