// R07 shading model: Default (dielectric: cloth, leather, wood, bone, stone). The code is in LitCommon.hlsli.
#include "LitCommon.hlsli"

PS_OUTPUT main(PS_INPUT input) { return ShadeLit(input); }
