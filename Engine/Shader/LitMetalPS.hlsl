#define SHADING_METAL 1
#include "LitCommon.hlsli"

PS_OUTPUT main(PS_INPUT input) { return ShadeLit(input); }
