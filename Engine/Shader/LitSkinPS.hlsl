// R07 shading model: Skin (light scattering under the surface). The code is in LitCommon.hlsli.
#define SHADING_SKIN 1
#include "LitCommon.hlsli"

PS_OUTPUT main(PS_INPUT input) { return ShadeLit(input); }
