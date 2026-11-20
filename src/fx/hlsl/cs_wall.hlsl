/* cs_wall.hlsl — traitement et génération des fonds (Direct3D 11, cs_5_0). */
#include "fx_hlsl.h"
#include "../fx_params.h"
#include "../fx_common.hlsli"

cbuffer WallCB : register(b0) { WallParams W; };
/* Vue sRGB : le filtrage (mips, bilinéaire) se fait en lumière linéaire. */
Texture2D<float4> gSource : register(t0);
SamplerState gLinearClamp : register(s0);
RWTexture2D<float4> gOut : register(u0);

float3 WallSource(float2 uv)
{
    return linear_to_srgb3(gSource.SampleLevel(gLinearClamp, uv, W.source.x).xyz);
}

#include "../fx_wall.hlsli"

[numthreads(8, 8, 1)]
void CSWall(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= (uint)W.size.x || id.y >= (uint)W.size.y)
        return;
    gOut[id.xy] = WallOutput(WallShade(float2((float)id.x + 0.5f, (float)id.y + 0.5f)));
}
