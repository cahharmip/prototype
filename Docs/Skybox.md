# Skybox + Cubemap-Averaged Floor Tint

Peripheral visual polish, written directly by AI as a one-off exception
(normally code goes in chat for hand-typing — this one was explicitly
handed over because it's mechanical DX11 boilerplate, not core mechanic
logic). Uses the `sky_17_2k` texture pack (equirect PNG + 6-face cubemap)
dropped into `Game/Assets/Texture/sky_17_2k/`.

## Why `Skybox` isn't a `GameObject`

Everything else (the actors' bodies, the arena, the enemy) is a `GameObject` with a
`MeshRenderer`, drawn generically by `DemoScene::Draw()`'s loop over
`m_objects`. A skybox breaks several of that pipeline's assumptions at once:

- It must be drawn **first**, before anything else, so later opaque
  objects naturally end up "in front" of it.
- Its world position must **follow the camera** (so it never appears to
  get closer/farther as the camera moves) but **never rotate** with it
  the way a normal object's `Transform` would if attached to the camera.
- It must **never write depth** — a skybox pixel should never be able to
  occlude something drawn afterward, no matter how the depth math works
  out, since it's meant to represent "infinitely far away."

Forcing all of that into `MeshRenderer`/`GameObject` would mean bolting
camera-follow and depth-state special cases onto a component every other
object also uses. Cleaner to keep `Skybox` a small standalone class that
`DemoScene` drives explicitly and only once per frame.

## TextureCube — a cubemap needs a different GPU resource than `Texture`

`Texture` (existing class) uploads one 2D image and creates a
`D3D11_SRV_DIMENSION_TEXTURE2D` view. A cubemap is a **texture array of 6
faces** with the `D3D11_RESOURCE_MISC_TEXTURECUBE` flag set on the
`D3D11_TEXTURE2D_DESC`, and a `D3D11_SRV_DIMENSION_TEXTURECUBE` view
instead — different resource shape, so it's a separate `TextureCube`
class ([TextureCube.h](../Engine/Core/TextureCube.h) /
[.cpp](../Engine/Core/TextureCube.cpp)) rather than an overload on
`Texture`.

**Face order matters and is fixed by Direct3D**: array slice 0 = +X,
1 = -X, 2 = +Y, 3 = -Y, 4 = +Z, 5 = -Z. The `sky_17_cubemap_2k` folder's
`px/nx/py/ny/pz/nz.png` naming already matches this order 1:1, so
`DemoScene::Init()` just lists them in that literal order:

```cpp
std::string skyFaces[6] = {
    ".../px.png", ".../nx.png", ".../py.png",
    ".../ny.png", ".../pz.png", ".../nz.png",
};
```

Get this order wrong and the sky renders mirrored/rotated wrong on
specific faces — hard to spot as "wrong order" at a glance, looks more
like "the sky looks a bit off."

## Sampling by direction, not UV

A normal object samples its texture with a 2D UV coordinate baked into
its vertices. A skybox instead samples with a **3D direction vector** —
which way is the camera looking, in the cube's local space. Since the
skybox cube is centered on the camera and the vertex shader never applies
any rotation to it, a cube vertex's **local position already points in
exactly the direction from the center to that vertex** — so the vertex
shader just forwards `input.position` straight through as the direction,
no extra math:

```hlsl
// SkyboxVertexShader.hlsl
output.direction = input.position;
```
```hlsl
// SkyboxPixelShader.hlsl
return skyTex.Sample(skySamp, normalize(input.direction));
```

`TextureCube`/cubemap sampling in HLSL takes a `float3` direction instead
of a `float2` UV — that's the whole reason the skybox needed its own
`SKYBOX_VS_OUTPUT`/`SKYBOX_PS_INPUT` structs instead of reusing
`Common.hlsli`'s `VS_OUTPUT`/`PS_INPUT` (those carry a `float2 uv`, not a
direction).

## Depth handling: draw first, never write depth

```cpp
D3D11_DEPTH_STENCIL_DESC dsd = {};
dsd.DepthEnable = TRUE;
dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; // test against existing depth, but never write
dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
```

`Skybox::Draw()` binds this depth-stencil state, draws the cube, then
immediately resets to `nullptr` (D3D11's default) afterward so it doesn't
leak into every other object's draw call. Because depth write is off, the
skybox can never block anything drawn later — combined with drawing it
*before* the `m_objects` loop in `DemoScene::Draw()`, everything else
naturally renders in front of it regardless of its actual computed depth.

## Following the camera without rotating

```cpp
DirectX::XMMATRIX skyboxWorld = DirectX::XMMatrixScaling(500.0f, 500.0f, 500.0f) *
    DirectX::XMMatrixTranslation(camPos.x, camPos.y, camPos.z);
```

Only scale (make the cube big enough to contain the whole scene) and
translation (recenter on the camera) — no rotation matrix anywhere in the
chain. `DemoScene::Draw()` builds this every frame from the camera's
current position and uploads it through the normal `Renderer::UpdateObject()`
path (same `ObjectBuffer`/b1 constant buffer everything else uses) right
before calling `Skybox::Draw()`.

## Floor tint — superseded by transparency (see update below)

~~Instead of a hardcoded white, `Floor::Init()` computes the average RGB
of `sky_17_2k.png` and uses that as the vertex color for the floor
quad.~~ Removed once the skybox was in place — see
**"Update: floor made fully transparent"** in
[archive/FloorAndBlobShadow.md](archive/FloorAndBlobShadow.md) for why and what replaced
it. Left this section in place so the reasoning trail isn't lost, in
case tinting is ever wanted again for a different reason.

## Known rough edges

- Skybox cube scale (500) is a guess — needs to be bigger than the
  camera's far clip plane or the far plane will clip through it.
- No mip-mapping on the cubemap (`MipLevels = 1`) — fine for a static
  background, would show aliasing if the sky ever needed to look sharp
  up close.
- The average-color floor tint is a flat single color, not a gradient or
  reflection — it just nudges the floor's hue toward the sky's overall
  color instead of staying pure white. Cheap trick, not real environment
  lighting.
