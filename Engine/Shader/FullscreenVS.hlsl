// One triangle bigger than the screen, built from the vertex index (0,1,2): no vertex buffer, no input layout.
// The part outside the screen is clipped for free; one triangle avoids the seam a two-triangle quad has.
struct FullscreenOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD;
};

FullscreenOut main(uint id : SV_VertexID)
{
    FullscreenOut o;
    o.uv = float2((id << 1) & 2, id & 2);                    // (0,0) (2,0) (0,2)
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}
