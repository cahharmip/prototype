#ifndef SHADER_SLOTS_HLSLI
#define SHADER_SLOTS_HLSLI

#define SLOT_CB_FRAME      0
#define SLOT_CB_OBJECT     1
#define SLOT_CB_MATERIAL   2
#define SLOT_CB_BONES      3
#define SLOT_CB_SHADOW     4

#define SLOT_TEX_BASE      0
#define SLOT_TEX_SHADOW    1
#define SLOT_TEX_NORMAL    2
#define SLOT_TEX_SPECULAR  3
#define SLOT_TEX_ENV       4

#define SLOT_SAMP_BASE     0
#define SLOT_SAMP_SHADOW   1
#define SLOT_SAMP_ENV      4
#define SLOT_CB_PARTICLE   5
#define SLOT_TEX_PARTICLE  5
#define SLOT_TEX_PARTICLE_DEPTH 6
#define SLOT_SAMP_PARTICLE 5

#define MAX_SKIN_BONES     300

#define SLOT_CB_POST       0
#define SLOT_TEX_POST_IN0  0
#define SLOT_TEX_POST_IN1  1
#define SLOT_TEX_POST_IN2  2
#define SLOT_TEX_POST_IN3  3
#define SLOT_TEX_POST_DEPTH 4
#define SLOT_SAMP_POST     0

#define REG_CAT(a, b) a##b
#define REG(kind, slot) REG_CAT(kind, slot)

#endif
