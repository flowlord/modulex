/* fx_common.hlsli — fonctions pures partagées par tous les noyaux LIGT.
 *
 * Dialecte commun HLSL (Direct3D 11, cs_5_0) / C++20 : voir fx_cpp.h.
 * Toutes les couleurs sont des valeurs sRGB d'affichage (0..1) ; l'alpha
 * est prémultiplié dans les résultats float4 sauf mention contraire.
 */
#ifndef LIGT_FX_COMMON_HLSLI
#define LIGT_FX_COMMON_HLSLI

FX_CONST float FX_PI = 3.14159265358979f;
FX_CONST float FX_TAU = 6.28318530717959f;

/* ---- utilitaires ----------------------------------------------------------- */
FXFN float sq(float x) { return x * x; }
FXFN float powp(float x, float e) { return pow(max(x, 0.0f), e); }
FXFN float3 f3(float s) { return float3(s, s, s); }
FXFN float4 f4(float s) { return float4(s, s, s, s); }
FXFN float2 xy4(float4 v) { return float2(v.x, v.y); }
FXFN float2 zw4(float4 v) { return float2(v.z, v.w); }
FXFN float3 rgb(float4 v) { return float3(v.x, v.y, v.z); }
FXFN float2 rot2(float2 v, float a)
{
    float c = cos(a);
    float s = sin(a);
    return float2(v.x * c - v.y * s, v.x * s + v.y * c);
}
FXFN float2 safe_normalize2(float2 v)
{
    float l = length(v);
    return l > 1e-6f ? v / l : float2(0.0f, 0.0f);
}
FXFN int to_int(float v) { return (int)(v + 0.5f); }

/* ---- composition en alpha prémultiplié --------------------------------------- */
FXFN float4 premul(float3 c, float a) { return float4(c.x * a, c.y * a, c.z * a, a); }
FXFN float3 unpremul(float4 c) { return c.w > 1e-5f ? float3(c.x, c.y, c.z) / c.w : f3(0.0f); }
/* « top » par-dessus « bottom ». */
FXFN float4 blend_over(float4 top, float4 bottom) { return top + bottom * (1.0f - top.w); }

/* ---- sRGB ------------------------------------------------------------------------ */
FXFN float srgb_to_linear(float c) { return c <= 0.04045f ? c / 12.92f : powp((c + 0.055f) / 1.055f, 2.4f); }
FXFN float linear_to_srgb(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * powp(c, 1.0f / 2.4f) - 0.055f; }
FXFN float3 srgb_to_linear3(float3 c) { return float3(srgb_to_linear(c.x), srgb_to_linear(c.y), srgb_to_linear(c.z)); }
FXFN float3 linear_to_srgb3(float3 c) { return float3(linear_to_srgb(c.x), linear_to_srgb(c.y), linear_to_srgb(c.z)); }
/* Luminance relative (entrée linéaire). */
FXFN float luma_linear(float3 c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }
/* Luma approchée sur valeurs sRGB (réglages d'image). */
FXFN float luma_srgb(float3 c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }

/* ---- hachage entier (identique CPU/GPU, sans sin()) --------------------------------- */
FXFN uint hash_u32(uint x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
FXFN float hash01(uint x, uint y, uint seed)
{
    uint h = hash_u32(x * 0x8da6b343U ^ hash_u32(y * 0xd8163841U ^ hash_u32(seed + 0x9e3779b9U)));
    return (float)(h >> 8) * (1.0f / 16777216.0f);
}

/* ---- distances signées (pixels, négatives à l'intérieur) ------------------------- */
FXFN float sd_rrect(float2 p, float2 h, float r)
{
    float rr = min(r, min(h.x, h.y));
    float qx = abs(p.x) - h.x + rr;
    float qy = abs(p.y) - h.y + rr;
    float ox = max(qx, 0.0f);
    float oy = max(qy, 0.0f);
    return sqrt(ox * ox + oy * oy) + min(max(qx, qy), 0.0f) - rr;
}

/* Superellipse |x|^n + |y|^n = h^n (« squircle », angles continus). Estimation
 * au premier ordre (F - 1) / |grad F| : exacte sur les axes et les diagonales
 * (F est homogène de degré 1), bornée à -h au centre. */
FXFN float sd_squircle(float2 p, float h, float n)
{
    float ax = max(abs(p.x) / h, 1e-5f);
    float ay = max(abs(p.y) / h, 1e-5f);
    float s = pow(ax, n) + pow(ay, n);
    float f = pow(s, 1.0f / n);
    float k = pow(s, 1.0f / n - 1.0f);
    float gx = pow(ax, n - 1.0f) * k;
    float gy = pow(ay, n - 1.0f) * k;
    float g = sqrt(gx * gx + gy * gy);
    return max((f - 1.0f) * h / max(g, 1e-4f), -h);
}

/* erf(x), erreur < 5e-4 (Abramowitz & Stegun 7.1.27). */
FXFN float fx_erf(float x)
{
    float a = abs(x);
    float d = 1.0f + a * (0.278393f + a * (0.230389f + a * (0.000972f + a * 0.078108f)));
    float d2 = d * d;
    float r = 1.0f - 1.0f / (d2 * d2);
    return x < 0.0f ? -r : r;
}
/* Couverture d'un bord flouté par une gaussienne de sigma donné. */
FXFN float blur_edge(float d, float sigma)
{
    return 0.5f - 0.5f * fx_erf(d / (max(sigma, 1e-4f) * 1.41421356f));
}

/* ---- bruit simplex 2D (Ian McEwan, Ashima Arts ; Stefan Gustavson — MIT) -------------
 * Arithmétique entière exacte en float32 : résultat identique CPU et GPU. */
FXFN float mod289(float x) { return x - floor(x * (1.0f / 289.0f)) * 289.0f; }
FXFN float permute289(float x) { return mod289((x * 34.0f + 1.0f) * x); }
FXFN float snoise(float2 v)
{
    float c0 = 0.211324865405187f;
    float c1 = 0.366025403784439f;
    float c2 = -0.577350269189626f;
    float c3 = 0.024390243902439f;
    float s = (v.x + v.y) * c1;
    float2 i = float2(floor(v.x + s), floor(v.y + s));
    float t = (i.x + i.y) * c0;
    float2 x0 = float2(v.x - i.x + t, v.y - i.y + t);
    float2 i1 = x0.x > x0.y ? float2(1.0f, 0.0f) : float2(0.0f, 1.0f);
    float2 x1 = float2(x0.x + c0 - i1.x, x0.y + c0 - i1.y);
    float2 x2 = float2(x0.x + c2, x0.y + c2);
    float ix = mod289(i.x);
    float iy = mod289(i.y);
    float p0 = permute289(permute289(iy) + ix);
    float p1 = permute289(permute289(iy + i1.y) + ix + i1.x);
    float p2 = permute289(permute289(iy + 1.0f) + ix + 1.0f);
    float m0 = max(0.5f - dot(x0, x0), 0.0f);
    float m1 = max(0.5f - dot(x1, x1), 0.0f);
    float m2 = max(0.5f - dot(x2, x2), 0.0f);
    m0 = m0 * m0;
    m0 = m0 * m0;
    m1 = m1 * m1;
    m1 = m1 * m1;
    m2 = m2 * m2;
    m2 = m2 * m2;
    float g0 = 2.0f * frac(p0 * c3) - 1.0f;
    float g1 = 2.0f * frac(p1 * c3) - 1.0f;
    float g2 = 2.0f * frac(p2 * c3) - 1.0f;
    float h0 = abs(g0) - 0.5f;
    float h1 = abs(g1) - 0.5f;
    float h2 = abs(g2) - 0.5f;
    float a0 = g0 - floor(g0 + 0.5f);
    float a1 = g1 - floor(g1 + 0.5f);
    float a2 = g2 - floor(g2 + 0.5f);
    m0 *= 1.79284291400159f - 0.85373472095314f * (a0 * a0 + h0 * h0);
    m1 *= 1.79284291400159f - 0.85373472095314f * (a1 * a1 + h1 * h1);
    m2 *= 1.79284291400159f - 0.85373472095314f * (a2 * a2 + h2 * h2);
    return 130.0f * (m0 * (a0 * x0.x + h0 * x0.y) + m1 * (a1 * x1.x + h1 * x1.y) + m2 * (a2 * x2.x + h2 * x2.y));
}

/* ---- métal liquide ------------------------------------------------------------------
 * Motif « liquidMetal » de Paper Design (@paper-design/shaders, Apache-2.0),
 * embarqué par le paquet MIT metal-fx (Jakub Antalik) et porté par osai-ui
 * (shaders/metal/metal.fx, composant Metal du Studio des effets d'OSAI 22).
 * Transcription fidèle dans le dialecte LIGT ; seule l'image figée (temps
 * constant) est utilisée : aucune icône animée. Voir THIRD_PARTY_NOTICES.md. */
struct MetalParams {
    float4 params;  /* répétition, douceur, décalage rouge, décalage bleu */
    float4 params2; /* distorsion, contour, angle (degrés), (libre) */
    float4 tint;    /* teinte « color burn » : rgb + quantité */
    float4 misc;    /* x temps, y côté du motif (px), z taille d'un pixel, w (libre) */
};

FXFN float4 metal_field(MetalParams m, float2 uv)
{
    float4 pr = m.params;
    float4 p2 = m.params2;
    float t = 0.3f * (m.misc.x + 2.8f);
    float cycle = pr.x * 2.0f;
    float uy = saturate(uv.y);
    float2 r = rot2(float2(uv.x - 0.5f, uv.y - 0.5f), (70.0f - p2.z) * FX_PI / 180.0f);
    float diag = r.x - r.y;
    float mmx = min(uv.x, 1.0f - uv.x);
    float mmy = min(uv.y, 1.0f - uv.y);
    float mx = powp(smoothstep(0.0f, 0.5f, mmx), 0.25f);
    float my = powp(smoothstep(0.0f, 0.5f, mmy), 0.25f);
    float edge = 1.2f * saturate(1.0f - mx * my);
    float2 g = float2(uv.x - 0.5f, uv.y - 0.5f);
    float dist = length(float2(g.x, g.y + 0.2f * diag));
    g = rot2(g, (0.25f - 0.2f * diag) * FX_PI);
    float direction = g.x;
    float bump = (1.0f - powp(1.8f * dist, 1.2f)) * powp(uy, 0.3f);
    float noise = snoise(float2(uv.x - t, uv.y - t));
    edge += (1.0f - edge) * p2.x * noise;
    float es = smoothstep(0.0f, 1.0f, edge);
    float cs = smoothstep(0.5f, 1.0f, p2.y);
    direction += diag;
    direction -= 2.0f * noise * diag * (es * (1.0f - es));
    direction *= lerp(1.0f, 1.0f - edge, cs);
    direction -= 1.7f * edge * cs;
    direction += 0.2f * powp(p2.y, 4.0f) * (1.0f - es);
    bump *= clamp(powp(uy, 0.1f), 0.3f, 1.0f);
    direction *= 0.1f + (1.1f - edge) * bump;
    direction *= 0.4f + 0.6f * (1.0f - smoothstep(0.5f, 1.0f, edge));
    direction += 0.18f * (smoothstep(0.1f, 0.2f, uy) * (1.0f - smoothstep(0.2f, 0.4f, uy)));
    direction += 0.03f * (smoothstep(0.1f, 0.2f, 1.0f - uy) * (1.0f - smoothstep(0.2f, 0.4f, 1.0f - uy)));
    direction *= 0.5f + 0.5f * uy * uy;
    direction *= cycle;
    direction -= t;
    return float4(direction, bump, edge, noise);
}

FXFN float metal_channel(float c1, float c2, float stripe, float3 w, float blur, float bump, float tint, float tint_amount)
{
    float ch = lerp(c2, c1, smoothstep(0.0f, 2.0f * blur, stripe));
    float border = w.x;
    ch = lerp(ch, c2, smoothstep(border, border + 2.0f * blur, stripe));
    border = w.x + 0.4f * (1.0f - bump) * w.y;
    ch = lerp(ch, c1, smoothstep(border, border + 2.0f * blur, stripe));
    border = w.x + 0.5f * (1.0f - bump) * w.y;
    ch = lerp(ch, c2, smoothstep(border, border + 2.0f * blur, stripe));
    border = w.x + w.y;
    ch = lerp(ch, c1, smoothstep(border, border + 2.0f * blur, stripe));
    float grad = lerp(c1, c2, smoothstep(0.0f, 1.0f, (stripe - w.x - w.y) / w.z));
    ch = lerp(ch, grad, smoothstep(border, border + 0.5f * blur, stripe));
    /* Teinte appliquée en « color burn ». */
    return lerp(ch, 1.0f - min(1.0f, (1.0f - ch) / max(tint, 0.0001f)), tint_amount);
}

/* Couleur du métal au point p (pixels, origine en haut à gauche d'une boîte
 * de taille « size » au centre de laquelle le motif est centré). */
FXFN float3 metal_color(MetalParams m, float2 p, float2 size)
{
    float world = max(m.misc.y, 1.0f);
    float2 uv = float2((p.x - size.x * 0.5f) / world + 0.5f, 1.0f - ((p.y - size.y * 0.5f) / world + 0.5f));
    float du = m.misc.z / world;
    float4 f = metal_field(m, uv);
    float fw = abs(metal_field(m, float2(uv.x + du, uv.y)).x - f.x) + abs(metal_field(m, float2(uv.x, uv.y + du)).x - f.x);
    fw = min(fw, 0.5f);
    float4 pr = m.params;
    float4 tint = m.tint;
    float cycle = pr.x * 2.0f;
    float bump = f.y;
    float edge = f.z;
    float noise = f.w;
    float uy = saturate(uv.y);
    float2 r = rot2(float2(uv.x - 0.5f, uv.y - 0.5f), (70.0f - m.params2.z) * FX_PI / 180.0f);
    float diag = r.x - r.y;
    float diag2 = r.x + r.y + 1.0f;
    float t1 = 0.12f / cycle * (1.0f - 0.4f * bump);
    float t2 = 0.07f / cycle * (1.0f + 0.4f * bump);
    float3 w = float3(cycle * t1, cycle * t2 - 0.02f * smoothstep(0.0f, 1.0f, edge + bump), 1.0f - t1 - t2);
    float disp = saturate(1.0f - bump);
    float bs = smoothstep(0.4f, 0.6f, bump);
    float red = disp + 0.03f * bump * noise
              + 5.0f * (smoothstep(-0.1f, 0.2f, uy) * (1.0f - smoothstep(0.1f, 0.5f, uy))) * (bs * (1.0f - smoothstep(0.4f, 1.0f, bump)))
              - diag;
    float blue = disp * 1.3f
               + (smoothstep(0.0f, 0.4f, uy) * (1.0f - smoothstep(0.1f, 0.8f, uy))) * (bs * (1.0f - smoothstep(0.4f, 0.8f, bump)))
               - 0.2f * edge;
    red *= pr.z / 20.0f;
    blue *= pr.w / 20.0f;
    float blur = max(pr.y / 15.0f + fw, 1e-4f);
    float c2b = 0.1f + 0.1f * smoothstep(0.7f, 1.3f, diag2);
    return float3(metal_channel(0.98f, 0.1f, frac(f.x + red), w, blur, bump, tint.x, tint.w),
                  metal_channel(0.98f, 0.1f, frac(f.x), w, blur, bump, tint.y, tint.w),
                  metal_channel(1.0f, c2b, frac(f.x - blue), w, blur, bump, tint.z, tint.w));
}

/* ---- Filtres classiques ---------------------------------------------------
 * Appliqués en sRGB après les effets, image fixe. f.x mode : 0 aucun,
 * 1 noir et blanc, 2 sépia, 3 vintage, 4 duotone, 5 pastel, 6 éclatant,
 * 7 froid, 8 chaud, 9 postérisation, 10 pixel art (échantillonnage par blocs,
 * voir fx_pixelate ; couleurs inchangées), 11 négatif. f.y quantité (0..1),
 * f.z niveaux de la postérisation, f.w taille des blocs (px). a, b : ombres et
 * lumières du duotone. */
FXFN float3 fx_filter(float3 c, float4 f, float4 a, float4 b)
{
    int mode = to_int(f.x);
    if (mode <= 0 || mode == 10) return c;
    float l = luma_srgb(c);
    float3 r = c;
    if (mode == 1) {
        r = f3(saturate((l - 0.5f) * 1.1f + 0.5f));
    } else if (mode == 2) {
        r = float3(0.393f * c.x + 0.769f * c.y + 0.189f * c.z,
                   0.349f * c.x + 0.686f * c.y + 0.168f * c.z,
                   0.272f * c.x + 0.534f * c.y + 0.131f * c.z);
    } else if (mode == 3) {
        float3 d = f3(0.07f) + lerp(f3(l), c, 0.6f) * 0.84f;
        r = d + float3(0.06f, 0.025f, -0.035f) * l + float3(-0.015f, 0.005f, 0.035f) * (1.0f - l);
    } else if (mode == 4) {
        r = lerp(rgb(a), rgb(b), smoothstep(0.02f, 0.98f, l));
    } else if (mode == 5) {
        r = lerp(lerp(f3(l), c, 0.55f), f3(1.0f), 0.3f);
    } else if (mode == 6) {
        r = (lerp(f3(l), c, 1.4f) - f3(0.5f)) * 1.1f + f3(0.5f);
    } else if (mode == 7) {
        r = float3(c.x * 0.82f, c.y * 0.95f + 0.015f, c.z * 1.12f + 0.06f);
    } else if (mode == 8) {
        r = float3(c.x * 1.14f + 0.06f, c.y * 1.02f + 0.02f, c.z * 0.78f);
    } else if (mode == 9) {
        float n = max(f.z, 2.0f) - 1.0f;
        r = float3(floor(c.x * n + 0.5f) / n, floor(c.y * n + 0.5f) / n, floor(c.z * n + 0.5f) / n);
    } else if (mode == 11) {
        r = f3(1.0f) - c;
    }
    return lerp(c, saturate(r), saturate(f.y));
}

/* Pixel art : chaque bloc prend la couleur de son centre. */
FXFN float2 fx_pixelate(float2 p, float block)
{
    if (block < 1.5f) return p;
    return float2((floor(p.x / block) + 0.5f) * block, (floor(p.y / block) + 0.5f) * block);
}

/* ---- voile de lisibilité --------------------------------------------------------------
 * Poids 0..1 au point uv du fond : bande douce sous la rangée des catégories
 * et la liste du XMB, plus forte à gauche où se trouvent les textes.
 * g = (haut de la bande, adoucissement, atténuation vers la droite). Partagé
 * par le traitement GPU du fond et par l'analyse de contraste (C++). */
FXFN float scrim_weight(float2 uv, float top, float feather, float right_fade)
{
    float v = smoothstep(top - feather, top + feather, uv.y);
    float h = 1.0f - right_fade * smoothstep(0.45f, 1.0f, uv.x);
    return v * h;
}

/* Bande de la barre d'état (46 px en haut de l'écran). */
FXFN float scrim_status_weight(float2 uv)
{
    return 1.0f - smoothstep(0.035f, 0.095f, uv.y);
}

#endif /* LIGT_FX_COMMON_HLSLI */
