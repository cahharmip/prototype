// R07 shading model: Metal (the reflection carries the colour, almost no diffuse). The code is in LitCommon.hlsli.
#define SHADING_METAL 1
#include "LitCommon.hlsli"

PS_OUTPUT main(PS_INPUT input) { return ShadeLit(input); }
