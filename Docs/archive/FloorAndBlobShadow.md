# Floor + Blob Shadow

> **Archived 12/02.** The floor and the blob shadow were removed from the game: the shadow map draws real
> shadows on the arena's own ground, so the transparent floor (whose only job was to receive the blob) and the
> blob were never drawn any more. Kept here as knowledge: how a fake contact shadow works and why it was built
> this way.

Peripheral visual polish (not core gameplay) — added directly by AI per the
"peripheral systems can be AI-written, core mechanic stays hand-typed" agreement.
Kept as reference so the principles can be recalled later.

## Goal

Plain white floor + a soft blurred shadow blob under the player, so the scene
doesn't read as "character floating on nothing." No real shadow mapping —
that would need a whole new render pass (depth-only pass from the light's
point of view, sampling that depth texture in the main pixel shader). Way
more engine work than a portfolio-polish item needs.

## Principle: fake blob shadow instead of real shadow mapping

A blob shadow is a flat, semi-transparent quad drawn on the ground under a
character, positioned at the character's (X, Z) every frame. It's not
physically correct (doesn't account for the light's actual angle, doesn't
self-shadow, doesn't cast onto other objects) but it reads as "grounded" at
a fraction of the cost. Common technique for secondary characters even in
shipped AAA games.

## Why `MeshRenderer::SetGeometry()` had to be implemented first

`MeshRenderer` only supported loading meshes from an FBX file
(`Load()` → `ResourceManager::LoadModel` → cached `MeshData*`). There was a
`SetGeometry()` stub that did nothing. Both the floor and the shadow blob
are just a flat quad — no reason to author an FBX file for that — so
`SetGeometry()` now actually builds an owned `MeshData` in memory:

```cpp
void MeshRenderer::SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount)
{
    m_ownedMeshData = std::make_unique<MeshData>();
    m_ownedMeshData->vertices.assign(vertices, vertices + vertexCount);
    m_ownedMeshData->indices.assign(indices, indices + indexCount);
    m_meshData = m_ownedMeshData.get();
}
```

`m_meshData` used to always point into ResourceManager's cache (shared,
not owned by MeshRenderer). For procedural geometry there's nothing to
share, so `MeshRenderer` owns its own `MeshData` this time
(`m_ownedMeshData`, a `unique_ptr`) instead.

Both `Floor::Init()` and `BlobShadow::Init()` build a simple quad by hand:

```cpp
VERTEX quad[4] = {
    { {-0.5f, 0.0f, -0.5f}, {0.0f, 1.0f}, {1,1,1,1}, {0,1,0}, {0,0,0,0}, {0,0,0,0} },
    { { 0.5f, 0.0f, -0.5f}, {1.0f, 1.0f}, {1,1,1,1}, {0,1,0}, {0,0,0,0}, {0,0,0,0} },
    { { 0.5f, 0.0f,  0.5f}, {1.0f, 0.0f}, {1,1,1,1}, {0,1,0}, {0,0,0,0}, {0,0,0,0} },
    { {-0.5f, 0.0f,  0.5f}, {0.0f, 0.0f}, {1,1,1,1}, {0,1,0}, {0,0,0,0}, {0,0,0,0} },
};
UINT idx[6] = { 0, 1, 2, 0, 2, 3 };
mesh->SetGeometry(quad, 4, idx, 6);
```

A unit quad (-0.5..0.5) on the XZ plane, normal pointing +Y (up). Actual
size comes from `transform->SetScale(...)` afterward — `Floor` scales it
to 60×60, `BlobShadow` to 1.5×1.5 (both are first guesses, tune by eye).

Bone index/weight fields are zeroed — `DefaultVertexShader.hlsl` (unlit,
no skinning) is used for both, so they're never read.

## Why the floor still uses the existing BlinnPhong shader

The floor should just look like a normal lit white surface, so it reuses
`DefaultVertexShader.hlsl` + `BlinnPhongPixelShader.hlsl` — same pair
`Player` uses for the (non-skinned) case, minus the bone buffer since
`Floor` has no `Skeleton` component (`MeshRenderer::Draw()` only touches
the bone constant buffer `if (Skeleton* skeleton = owner->GetComponent<Skeleton>())`
— null for Floor, safely skipped).

White comes from vertex color, not a texture: `SampleBaseColor()` in
`Common.hlsli` falls back to vertex color when the bound texture is empty/
black, and no texture was ever bound (`m_meshData->texture` stays empty).

## Blob shadow shader — soft edge without a texture asset

`BlobShadowPixelShader.hlsl`, reusing the same unlit vertex shader:

```hlsl
float2 centered = input.uv - 0.5f;
float dist = length(centered) * 2.0f;         // 0 at quad center, 1 at edge
float alpha = 1.0f - smoothstep(0.4f, 1.0f, dist);
alpha *= 0.5f;                                 // soft shadow, not solid black
output.RGBColor = float4(0, 0, 0, alpha);
```

`smoothstep(0.4, 1.0, dist)` ramps from 0 to 1 as `dist` goes from 0.4 to
1.0 — subtracting that from 1 gives a disc that's fully opaque near the
center and fades smoothly to 0 past 40% of the radius. No blur texture,
no extra blur pass — the softness is computed procedurally per-pixel.

## Alpha blending — new to the renderer

Nothing in the renderer blended before (opaque only). Blending needed a
real blend state, added as a `static` inside `MeshRenderer::Draw()` —
same lazy-create-once pattern already used there for the no-cull
rasterizer state — instead of touching `Renderer`/`DemoScene` globally:

```cpp
if (m_useAlphaBlend)
{
    // create s_alphaBlendState once (SrcAlpha / InvSrcAlpha, standard "over" blend)
    context->OMSetBlendState(s_alphaBlendState.Get(), blendFactor, 0xffffffff);
}
else
{
    context->OMSetBlendState(nullptr, nullptr, 0xffffffff); // back to opaque default
}
```

Every `MeshRenderer::Draw()` call explicitly sets the blend state one way
or the other, so draw order doesn't leave a stale blend state bleeding
into the next object.

`MeshRenderer::SetAlphaBlend(true)` is only called on `BlobShadow` — the
floor and the player stay opaque.

## Draw order matters for the blend to look right

`DemoScene::Draw()` just iterates `m_objects` in insertion order and
draws whatever has a `MeshRenderer`. For the shadow's semi-transparent
quad to blend *over* the opaque floor/player correctly, it has to be
drawn *after* them. That's why `BlobShadow` is pushed into `m_objects`
last in `DemoScene::Init()`:

```cpp
m_floor = ...;      m_objects.push_back(std::move(m_floor));      // 1st: opaque background
// player, enemy...                                                // opaque
m_blobShadow = ...; m_objects.push_back(std::move(m_blobShadow));  // last: blended on top
```

## Following the player

`BlobShadow::Update()` reads the target `GameObject`'s position every
frame and snaps its own X/Z to match, with Y pinned just above the floor
(`0.01f`) to avoid z-fighting with the floor quad at the same height:

```cpp
void BlobShadow::Update(float deltaTime)
{
    GameObject::Update(deltaTime);
    if (m_target != nullptr)
    {
        DirectX::XMFLOAT3 targetPos = m_target->transform->GetPosition();
        transform->SetPosition(targetPos.x, 0.01f, targetPos.z);
    }
}
```

`m_target` is wired from `DemoScene::Init()` — note the existing player
loop moved `m_player` into `m_objects` *inside* the loop, leaving the
`m_player` member null afterward, so the raw pointer has to be captured
into a local (`playerPtr`) *before* the move, then handed to
`blobShadow->SetTarget(playerPtr)`.

## Update: floor made fully transparent (after the skybox was added)

Once a real skybox with a horizon color existed (see
[Skybox.md](Skybox.md)), the opaque white/tinted floor became redundant —
the skybox already reads as "ground color" at the horizon. `Floor` now
renders fully transparent (`XMFLOAT4{0,0,0,0}` vertex color +
`SetAlphaBlend(true)`), so only the blob shadow is actually visible on
it. The `ComputeAverageColor()` tint step from the section above was
removed since its output is invisible either way now.

This also surfaced a gap in `MeshRenderer::Draw()`: alpha-blended draws
were still writing depth (default D3D11 behavior), which is wrong for
anything transparent — an invisible surface shouldn't still be able to
occlude or z-fight with something drawn near it, like the shadow blob
sitting 0.01 units above this same floor. Fixed by pairing
`m_useAlphaBlend` with a `D3D11_DEPTH_WRITE_MASK_ZERO` depth-stencil
state (same lazy-static pattern as the blend state itself) — blended
objects now test depth but never write it, matching what `Skybox`
already did for the same reason.

## Known rough edges / things worth tuning by eye

- `Floor` scale (60×60) and `BlobShadow` scale (1.5×1.5) are first
  guesses — the actual model's real-world size after the `0.01f` scale
  applied in `DemoScene::Init()` wasn't measured, just estimated.
- Blob shadow opacity/softness (`0.4f` smoothstep start, `0.5f` max alpha)
  are also first guesses — adjust directly in `BlobShadowPixelShader.hlsl`.
- No self-shadowing, no occlusion, no light-direction awareness — it's a
  flat trick, not real shadow math. Fine for a portfolio "grounds the
  character" pass, not something to build combat logic on top of.
