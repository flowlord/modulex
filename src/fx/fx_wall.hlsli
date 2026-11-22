/* fx_wall.hlsli — traitement et génération des fonds d'écran (HLSL / C++).
 *
 * L'hôte fournit, avant l'inclusion :
 *   W                      paramètres WallParams ;
 *   float3 WallSource(uv)  image source recadrée en 16:9 (sRGB), uv dans [0, 1].
 *
 * Modes (W.fx.w) : 0 image importée, 1 dégradé, 2 aurore, 3 métal liquide,
 * 4 bulles de verre. Viennent ensuite les réglages (luminosité, contraste,
 * saturation, teinte, vignette), le voile de lisibilité et le grain.
 */
#ifndef LIGT_FX_WALL_HLSLI
#define LIGT_FX_WALL_HLSLI

FXFN float WallAspect() { return W.size.x * W.size.w; }

FXFN float3 WallGradient(float2 uv)
{
    float ang = W.gen0.x * FX_PI / 180.0f;
    float2 d = float2(cos(ang), sin(ang));
    float2 c = float2(uv.x - 0.5f, (uv.y - 0.5f) / WallAspect());
    float t = saturate(dot(c, d) * 1.1f + 0.5f);
    float3 col = t < 0.5f ? lerp(rgb(W.genA), rgb(W.genB), smoothstep(0.0f, 1.0f, t * 2.0f))
                          : lerp(rgb(W.genB), rgb(W.genC), smoothstep(0.0f, 1.0f, t * 2.0f - 1.0f));
    /* Halo doux derrière la sélection du XMB (catégorie active). */
    float2 hc = float2(0.27f, 0.38f);
    float2 q = float2((uv.x - hc.x) * WallAspect(), uv.y - hc.y);
    float r2 = dot(q, q) / sq(max(W.gen0.y, 0.05f) * 0.42f);
    col = lerp(col, rgb(W.genD), W.genD.w * W.gen0.w * exp(-r2));
    col = col + f3(0.010f * snoise(float2(uv.x * 2.3f + W.fx.z, uv.y * 2.3f)));
    return col;
}

FXFN float3 WallAurora(float2 uv)
{
    uint seed = (uint)W.fx.z;
    float aspect = WallAspect();
    float3 col = rgb(W.genA);
    FX_UNROLL
    for (int i = 0; i < 4; ++i) {
        float fi = (float)i;
        float2 ctr = float2(0.1f + 0.8f * hash01((uint)i, 11U, seed), 0.18f + 0.62f * hash01((uint)i, 23U, seed));
        float2 q = float2((uv.x - ctr.x) * aspect, uv.y - ctr.y);
        q = rot2(q, (hash01((uint)i, 37U, seed) - 0.5f) * 0.9f);
        float wave = 0.16f * snoise(float2(q.x * 1.6f + fi * 3.7f, fi * 1.3f + W.gen0.z));
        float thick = (0.05f + 0.07f * hash01((uint)i, 41U, seed)) * max(W.gen0.y, 0.2f);
        float band = exp(-sq(q.y + wave) / sq(thick)) * exp(-sq(q.x) / sq(0.62f * aspect));
        float3 lc = i == 0 ? rgb(W.genB) : (i == 1 ? rgb(W.genC) : (i == 2 ? rgb(W.genD) : lerp(rgb(W.genB), rgb(W.genD), 0.5f)));
        col = col + lc * (band * 0.85f * W.gen0.w);
    }
    /* Compression douce des hautes lumières. */
    return f3(1.0f) - float3(exp(-col.x * 1.15f), exp(-col.y * 1.15f), exp(-col.z * 1.15f)) * 0.98f;
}

FXFN float3 WallMetal(float2 px)
{
    MetalParams m;
    m.params = W.metal0;
    m.params2 = float4(W.metal1.x, W.metal1.y, W.metal1.z, 0.0f);
    m.tint = W.metalTint;
    /* Motif agrandi (2,6 × la hauteur) : seules les coulées centrales du métal
     * liquide restent visibles, sans la silhouette prévue pour un bouton. */
    m.misc = float4(W.metal1.w, W.size.y * 2.6f * max(W.gen0.y, 0.2f), 1.0f, 0.0f);
    float3 mc = metal_color(m, px, float2(W.size.x, W.size.y));
    /* Assombri vers la base pour garder un fond lisible. */
    return lerp(rgb(W.genA), mc, saturate(W.gen0.w * 0.85f));
}

FXFN float3 WallBubbles(float2 uv)
{
    uint seed = (uint)W.fx.z;
    float aspect = WallAspect();
    float3 col = lerp(rgb(W.genA), rgb(W.genB), smoothstep(0.0f, 1.0f, uv.y * 0.8f + uv.x * 0.2f));
    FX_UNROLL
    for (int i = 0; i < 7; ++i) {
        float2 ctr = float2(hash01((uint)i, 5U, seed), hash01((uint)i, 9U, seed));
        float r = (0.05f + 0.16f * hash01((uint)i, 13U, seed)) * max(W.gen0.y, 0.2f);
        float2 q = float2((uv.x - ctr.x) * aspect, uv.y - ctr.y);
        float d = length(q) - r;
        float inside = 1.0f - smoothstep(-0.002f, 0.002f, d);
        float rim = exp(-sq(d / 0.006f));
        float2 nq = safe_normalize2(q);
        float lit = saturate(dot(nq, float2(-0.6f, -0.8f)));
        float3 tint = i % 2 == 0 ? rgb(W.genC) : rgb(W.genD);
        col = lerp(col, lerp(col, tint, 0.35f) + f3(0.06f), inside * 0.55f * W.gen0.w);
        col = col + f3(rim * (0.15f + 0.55f * lit) * W.gen0.w);
    }
    return col;
}

FXFN float3 WallAdjust(float3 c, float2 uv)
{
    /* Exposition en lumière linéaire. */
    float3 lin = srgb_to_linear3(saturate(c));
    lin = lin * exp2(W.adjust.x * 1.5f);
    c = linear_to_srgb3(saturate(lin));
    /* Contraste et saturation autour du gris moyen. */
    c = (c - f3(0.5f)) * (1.0f + W.adjust.y) + f3(0.5f);
    float l = luma_srgb(c);
    c = lerp(f3(l), c, 1.0f + W.adjust.z);
    /* Teinte : chrominance de la teinte, luminance conservée. */
    float3 tint = rgb(W.tint);
    float tl = max(luma_srgb(tint), 0.05f);
    c = lerp(c, tint * (luma_srgb(saturate(c)) / tl), W.tint.w);
    /* Vignette. */
    float2 v = float2((uv.x - 0.5f) * 1.0f, (uv.y - 0.5f) * 0.9f);
    c = c * (1.0f - W.fx.x * smoothstep(0.35f, 1.0f, length(v) * 1.25f));
    return saturate(c);
}

FXFN float4 WallShade(float2 px)
{
    float2 uv0 = float2(px.x * W.size.z, px.y * W.size.w);
    /* Pixel art : l'image est échantillonnée par blocs (filtre classique). */
    float2 pb = fx_pixelate(px, W.filter0.w);
    float2 uv = float2(pb.x * W.size.z, pb.y * W.size.w);
    int mode = to_int(W.fx.w);
    float3 c;
    if (mode == 1) c = WallGradient(uv);
    else if (mode == 2) c = WallAurora(uv);
    else if (mode == 3) c = WallMetal(pb);
    else if (mode == 4) c = WallBubbles(uv);
    else c = WallSource(uv);
    c = WallAdjust(c, uv);
    c = fx_filter(c, W.filter0, W.filterA, W.filterB);
    /* Voile de lisibilité (même fonction que l'analyse de contraste), toujours
     * appliqué après le filtre et sans blocs : la lisibilité reste garantie. */
    float sw = scrim_weight(uv0, W.scrim.y, W.scrim.z, W.scrim.w);
    c = lerp(c, rgb(W.scrimCol), saturate(W.scrim.x * sw + W.scrimCol.w * scrim_status_weight(uv0)));
    /* Grain et tramage. */
    float n = hash01((uint)px.x, (uint)px.y, (uint)W.fx.z ^ 0x27d4eb2dU) - 0.5f;
    c = c + f3(n * (W.fx.y * 0.06f + W.out0.y * (1.0f / 255.0f)));
    return float4(saturate(c), 1.0f);
}

FXFN float4 WallOutput(float4 c)
{
    return W.out0.x > 0.5f ? float4(c.z, c.y, c.x, c.w) : c;
}

#endif /* LIGT_FX_WALL_HLSLI */
