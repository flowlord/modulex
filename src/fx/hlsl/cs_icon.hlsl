/* cs_icon.hlsl — shader de calcul des icônes (Direct3D 11, cs_5_0). */
#include "fx_hlsl.h"
#include "../fx_params.h"
#include "../fx_common.hlsli"

cbuffer IconCB : register(b0) { IconParams U; };
Texture2D<float> gGlyph : register(t0);
Texture2D<float> gGlyphSoft : register(t1);
Texture2D<float4> gBackdrop : register(t2);
SamplerState gLinearClamp : register(s0);
RWTexture2D<float4> gOut : register(u0);

float GlyphSharp(float2 p) { return gGlyph.SampleLevel(gLinearClamp, p * U.canvas.y, 0.0f); }
float GlyphSoft(float2 p) { return gGlyphSoft.SampleLevel(gLinearClamp, p * U.canvas.y, 0.0f); }
float4 Backdrop(float2 uv) { return gBackdrop.SampleLevel(gLinearClamp, uv, 0.0f); }

#include "../fx_icon.hlsli"

[numthreads(8, 8, 1)]
void CSIcon(uint3 id : SV_DispatchThreadID)
{
    uint s = (uint)U.canvas.x;
    if (id.x >= s || id.y >= s)
        return;
    gOut[id.xy] = IconOutput(IconShade(float2((float)id.x + 0.5f, (float)id.y + 0.5f)));
}
