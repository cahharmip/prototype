// R09 the ONE binding map (バインディング表) for every constant buffer (b), texture (t) and sampler (s) slot.
// Included by the HLSL and by the C++ (plain #defines are valid in both), so a slot is written in one place and
// C++ binds exactly where the shader reads. Before: the numbers were repeated in about 8 files and t4 meant two
// different things.
#ifndef SHADER_SLOTS_HLSLI
#define SHADER_SLOTS_HLSLI

// ---- scene passes (meshes, sky, particles) ----
#define SLOT_CB_FRAME      0   // FrameBufferData (Types.h): camera, lights, fog, per-view settings
#define SLOT_CB_OBJECT     1   // ObjectBufferData: world matrix
#define SLOT_CB_MATERIAL   2   // MaterialBufferData: one Material's parameters
#define SLOT_CB_BONES      3   // BoneConstantBufferData: skinning
#define SLOT_CB_SHADOW     4   // ShadowMap::Constants: the sun's matrix + filter settings

#define SLOT_TEX_BASE      0   // the mesh's colour texture (the sky's cube for the skybox)
#define SLOT_TEX_SHADOW    1   // the shadow map (depth from the sun)
#define SLOT_TEX_NORMAL    2   // normal map
#define SLOT_TEX_SPECULAR  3   // specular map
#define SLOT_TEX_ENV       4   // the sky cube for reflections

#define SLOT_SAMP_BASE     0   // the texture's own sampler (wrap, anisotropic)
#define SLOT_SAMP_SHADOW   1   // comparison sampler (hardware PCF)
#define SLOT_SAMP_ENV      4   // the sky cube's sampler (trilinear)
#define SLOT_CB_PARTICLE   5   // ParticleSystem::ParticleConstants: near / far for soft particles
#define SLOT_TEX_PARTICLE  5   // the VFX atlas (flipbook sheets)
#define SLOT_TEX_PARTICLE_DEPTH 6 // the scene depth, read through a read-only depth view (soft particles)
#define SLOT_SAMP_PARTICLE 5   // clamp, mips 0..3 (no bleed between atlas cells)

// the skinning palette size, shared: the C++ array (Types.h BoneConstantBufferData) and the HLSL cbuffer
#define MAX_SKIN_BONES     300

// ---- post passes (full-screen) ----
#define SLOT_CB_POST       0   // PostProcess::Constants
#define SLOT_TEX_POST_IN0  0   // a pass's inputs, in the order PostProcess::Fullscreen binds them
#define SLOT_TEX_POST_IN1  1
#define SLOT_TEX_POST_IN2  2
#define SLOT_TEX_POST_IN3  3
#define SLOT_TEX_POST_DEPTH 4  // the scene depth, for every post pass
#define SLOT_SAMP_POST     0   // linear clamp

// HLSL: register(REG(t, SLOT_TEX_BASE)) -> register(t0). Two levels so the slot macro expands before pasting.
#define REG_CAT(a, b) a##b
#define REG(kind, slot) REG_CAT(kind, slot)

#endif
