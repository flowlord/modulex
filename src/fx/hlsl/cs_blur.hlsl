/* cs_blur.hlsl — flou gaussien séparable d'un masque (Direct3D 11, cs_5_0).
 * Même pondération que le CPU de référence (CpuRenderer::blurMask). */
#include "fx_hlsl.h"
#include "../fx_params.h"

cbuffer BlurCB : register(b0) { BlurParams B; };
Texture2D<float> gIn : register(t0);
RWTexture2D<float> gOut : register(u0);

[numthreads(16, 16, 1)]
void CSBlur(uint3 id : SV_DispatchThreadID)
{
    int w = (int)B.b1.x;
    int h = (int)B.b1.y;
    if ((int)id.x >= w || (int)id.y >= h)
        return;
    float sigma = max(B.b0.x, 0.01f);
    int radius = (int)B.b0.y;
    int2 dir = B.b0.z > 0.5f ? int2(1, 0) : int2(0, 1);
    float inv = -0.5f / (sigma * sigma);
    float acc = 0.0f;
    float wsum = 0.0f;
    [loop]
    for (int k = -radius; k <= radius; ++k) {
        int2 q = int2(id.xy) + dir * k;
        q = clamp(q, int2(0, 0), int2(w - 1, h - 1));
        float wt = exp((float)(k * k) * inv);
        acc += gIn.Load(int3(q, 0)) * wt;
        wsum += wt;
    }
    gOut[id.xy] = acc / wsum;
}
