# Material ID map (マテリアルIDマップ): one value per atlas pixel saying which material slot that part of the model
# belongs to. MeshRenderer::SplitIntoSlots reads it at load time and splits the mesh into one submesh per slot, so
# each part draws with its own material and its own shading model (shader). Pixel value = slot * 100:
#   0   default  (cloth, leather, wood, bone, stone)  -> LitDefaultPS
#   100 skin                                         -> LitSkinPS
#   200 metal                                        -> LitMetalPS
# Built from the diffuse + the maps made before (the generated specular map = where the metal is; the skin
# masks' logic). In a studio the artist paints this, or the model arrives already split into material slots.
# usage: python make_material_ids.py <diffuse.png> <specular.png> <out.png> <fighter|monster>
import sys
import numpy as np
from PIL import Image

diffuse, specular, out, mode = sys.argv[1:5]
rgb = np.asarray(Image.open(diffuse).convert("RGB")).astype(np.float32) / 255.0
H, W = rgb.shape[:2]
spec = np.asarray(Image.open(specular).convert("RGB").resize((W, H))).astype(np.float32) / 255.0


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


mx = rgb.max(axis=2); mn = rgb.min(axis=2)
sat = (mx - mn) / np.maximum(mx, 1e-4)
ids = np.zeros((H, W), np.uint8)
if mode == "fighter":
    metal = spec.mean(axis=2) > 0.36                            # the generated spec map marks metal bright
    skin = np.zeros((H, W), bool)
    skin[: int(0.56 * H), : int(0.205 * W)] = True             # face, ear, torso block of the atlas
    skin &= mx > 0.04
    skin &= mx < 0.85                                           # not the gold / gem bits in that block
    ids[metal] = 2
    ids[skin] = 1                                               # skin wins where they overlap (the face block)
else:
    hide = (smooth(0.55, 0.38, sat) * smooth(0.75, 0.55, mx)) > 0.5
    red = (rgb[..., 0] > rgb[..., 1] * 1.35) & (sat > 0.35)    # leather straps, horn, wood
    hide &= ~red
    metal = (sat < 0.12) & (mx > 0.6)                          # the grey-white spikes on the straps
    ids[hide] = 1
    ids[metal] = 2
# per-piece clean-up (a plate = one material, not a patchwork) happens in the engine's split, which knows the
# mesh's real pieces (triangles sharing vertices = one UV shell): MeshRenderer::SplitIntoSlots votes per piece.
Image.fromarray(ids * 100).save(out)
for k, name in enumerate(["default", "skin", "metal"]):
    print("%-8s %.2f" % (name, float((ids == k).mean())))
