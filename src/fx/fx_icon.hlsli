/* fx_icon.hlsli — noyau des icônes arrondies de LIGT (HLSL / C++).
 *
 * L'hôte fournit, avant l'inclusion :
 *   U                      paramètres IconParams (tampon constant ou membre C++) ;
 *   float  GlyphSharp(p)   couverture du pictogramme au pixel p du canevas ;
 *   float  GlyphSoft(p)    même masque flouté (sigma = profondeur) ;
 *   float4 Backdrop(uv)    fond capturé (sRGB, opaque), uv dans [0, 1].
 *
 * Une icône = ombre portée + plaque (forme arrondie et matière) + pictogramme.
 * Matières : 0 plat dégradé, 1 métal (osai-ui Metal, image figée),
 * 2 verre liquide, 3 verre givré (lait ou fumé, comme les dossiers d'OSAI
 * Fichiers), 4 verre clair transparent.
 *
 * Paramètres de matière (mat0..mat2, colA, colB) :
 *   plat     colA haut, colB bas ; mat0 = (liseré, ombrage du biseau, brillance, -)
 *   métal    colA dessous du métal ; metal0..2, metalTint, halo0..1, haloCol
 *   liquide  colA teinte + quantité ; mat0 = (réfraction px, dispersion, grossissement, luminosité)
 *            mat1 = (spéculaire, liseré, caustique, opacité du corps si transparent)
 *            mat2 = (-, épaisseur des bords, brillance spéculaire (exposant), -)
 *   givré    colA ton + quantité ; mat0 = (grain, reflet, liseré, opacité si transparent)
 *            mat1 = (opacité du ton en haut, en bas, -, -)
 *   clair    colA corps + alpha ; colB bord ; mat0 = (épaisseur des bords, spéculaire, liseré, caustique)
 *            mat2 = (-, -, exposant spéculaire, -)
 */
#ifndef LIGT_FX_ICON_HLSLI
#define LIGT_FX_ICON_HLSLI

struct IconGeo {
    float2 p;    /* pixel (centre) */
    float sd;    /* distance signée au bord de la plaque (px) */
    float2 n2;   /* normale 2D sortante */
    float t;     /* 0 au bord, 1 au-delà du biseau */
    float cov;   /* couverture anticrénelée */
    float3 n;    /* normale 3D du biseau */
};

struct GlassLight {
    float rimA;  /* liseré côté lumière */
    float rimB;  /* reflet interne côté opposé */
    float spec;  /* spéculaire (Blinn-Phong) */
    float filet; /* filet lumineux d'un pixel le long du bord */
};

FXFN float IconShapeSD(float2 p)
{
    float2 q = p - float2(U.geo.x, U.geo.y);
    int kind = to_int(U.shape.x);
    float h = U.shape.y;
    if (kind == 1) return sd_rrect(q, float2(h, h), U.shape.z);
    if (kind == 2) return length(q) - h;
    return sd_squircle(q, h, U.shape.w);
}

FXFN IconGeo IconMakeGeo(float2 p)
{
    IconGeo g;
    g.p = p;
    g.sd = IconShapeSD(p);
    float dx = IconShapeSD(p + float2(0.5f, 0.0f)) - IconShapeSD(p - float2(0.5f, 0.0f));
    float dy = IconShapeSD(p + float2(0.0f, 0.5f)) - IconShapeSD(p - float2(0.0f, 0.5f));
    g.n2 = safe_normalize2(float2(dx, dy));
    g.cov = saturate(0.5f - g.sd / max(U.canvas.z, 0.25f));
    g.t = saturate(-g.sd / max(U.geo.z, 1.0f));
    /* Biseau en quart de cercle : pente (1 - t) / sqrt(1 - (1 - t)^2). */
    float u = 1.0f - g.t;
    float slope = u * rsqrt(max(1.0f - u * u, 0.0025f));
    g.n = normalize(float3(g.n2.x * slope, g.n2.y * slope, 1.0f));
    return g;
}

FXFN float2 IconLight2() { return float2(U.light.x, U.light.y); }
FXFN float3 IconLight3() { return float3(U.light.x * U.light.w, U.light.y * U.light.w, U.light.z); }

FXFN float IconYY(float2 p)
{
    float h = U.shape.y;
    return saturate((p.y - (U.geo.y - h)) / max(2.0f * h, 1.0f));
}

/* Fond vu à travers le verre : capturé (texture) ou synthétique (dégradé). */
FXFN float3 IconBackdropAt(float2 p)
{
    if (to_int(U.material.z) == 1) {
        float2 uv = float2(p.x * U.backdrop0.x + U.backdrop0.z, p.y * U.backdrop0.y + U.backdrop0.w);
        return rgb(Backdrop(uv));
    }
    return lerp(rgb(U.synthTop), rgb(U.synthBottom), IconYY(p));
}

FXFN GlassLight IconGlassLight(IconGeo g, float spec_pow)
{
    float2 l2 = IconLight2();
    float3 l3 = IconLight3();
    float facing = saturate(dot(g.n2, l2));
    float away = saturate(-dot(g.n2, l2));
    float fres = powp(1.0f - g.n.z, 2.5f);
    GlassLight o;
    o.rimA = fres * (0.25f + 0.75f * facing);
    o.rimB = fres * away;
    float3 hv = normalize(l3 + float3(0.0f, 0.0f, 1.0f));
    o.spec = powp(saturate(dot(g.n, hv)), spec_pow) * (1.0f - 0.85f * g.t);
    float ln = saturate(1.0f - abs(g.sd + 1.15f) / 0.85f);
    o.filet = ln * (0.35f + 0.65f * facing);
    return o;
}

/* Caustique : lumière concentrée du côté opposé à la source. */
FXFN float IconCaustic(IconGeo g, float amount, float spread)
{
    float h = U.shape.y;
    float2 cc = float2(U.geo.x, U.geo.y) - IconLight2() * (h * 0.52f);
    float2 d = g.p - cc;
    return amount * exp(-dot(d, d) / sq(h * spread)) * g.t;
}

FXFN MetalParams IconMetal(float world)
{
    MetalParams m;
    m.params = U.metal0;
    m.params2 = float4(U.metal1.x, U.metal1.y, U.metal1.z, 0.0f);
    m.tint = U.metalTint;
    m.misc = float4(U.metal1.w, world, 1.0f, 0.0f);
    return m;
}

/* ---- matières -------------------------------------------------------------------------- */

FXFN float4 MatFlat(IconGeo g)
{
    float yy = IconYY(g.p);
    float3 c = lerp(rgb(U.colA), rgb(U.colB), smoothstep(0.0f, 1.0f, yy));
    float3 l3 = IconLight3();
    float2 l2 = IconLight2();
    c = c * (1.0f + U.mat0.y * (dot(g.n, l3) - l3.z));
    c = lerp(c, f3(1.0f), U.mat0.z * 0.22f * (1.0f - smoothstep(0.0f, 0.55f, yy)) * g.t);
    float ln = saturate(1.0f - abs(g.sd + 1.0f) / 0.8f);
    c = lerp(c, f3(1.0f), saturate(ln * U.mat0.x * saturate(0.25f + dot(g.n2, l2))));
    c = c * (1.0f - 0.18f * ln * saturate(-dot(g.n2, l2)));
    return premul(saturate(c), g.cov * U.material.y);
}

FXFN float4 MatMetal(IconGeo g)
{
    /* Types du composant Metal d'osai-ui (metal.fx) appliqués à la plaque :
     * 0 plein (motif sur toute la plaque), 1 Badge (motif + cœur blanc sous le
     * pictogramme), 2 anneau (Circle button : liseré de métal, plaque sombre). */
    float h = U.shape.y;
    float2 box_min = float2(U.geo.x - h, U.geo.y - h);
    float2 box = float2(2.0f * h, 2.0f * h);
    float3 base = rgb(U.colA);
    float s = U.metal2.y;
    int mode = to_int(U.metal2.w);
    float k = max(U.metalRing.w, 0.01f);
    float2 l2 = IconLight2();
    float3 mc = metal_color(IconMetal(U.metal2.x), g.p - box_min, box);
    float4 res;
    if (mode == 2) {
        /* Anneau : la plaque garde sa couleur, le biseau devient métal. */
        float ring = saturate(0.5f - (g.sd + U.metalRing.z) / max(U.canvas.z, 0.25f));
        float yy = IconYY(g.p);
        float3 inner = base * (1.12f - 0.3f * yy);
        inner = lerp(inner, f3(1.0f), 0.18f * (1.0f - smoothstep(0.0f, 0.45f, yy)) * ring);
        float3 c = lerp(lerp(base, mc, s), inner, ring);
        c = c * (1.0f + 0.18f * (1.0f - g.t) * dot(g.n2, l2) * (1.0f - ring));
        res = premul(saturate(c), g.cov * U.material.y);
        /* Ombre interne sous l'anneau. */
        float lip = ring * exp(-sq((g.sd + U.metalRing.z) / (2.5f * k)));
        res = float4(rgb(res) * (1.0f - 0.35f * lip), res.w);
    } else {
        float3 c = lerp(base, mc, s);
        c = c * (1.0f + 0.22f * (1.0f - g.t) * dot(g.n2, l2));
        res = premul(saturate(c), g.cov * U.material.y);
        if (mode == 1) {
            /* Cœur blanc sous le libellé et lueur interne (calques du Badge). */
            float4 bg = U.metalBadge;
            float2 e = float2((g.p.x - U.geo.x) / max(h * bg.x, 1.0f), (g.p.y - U.geo.y) / max(h * bg.x, 1.0f));
            float core = bg.w * (1.0f - smoothstep(bg.y, bg.y + max(bg.z, 0.001f), length(e)));
            res = blend_over(f4(saturate(core) * g.cov), res);
            float top = U.metalRing.x * saturate(1.0f - (g.p.y - box_min.y) / max(box.y * 0.6f, 1.0f));
            float glow = U.metalRing.y * exp(-sq(g.sd / (3.0f * k)));
            res = blend_over(f4(saturate(top * 0.6f + glow * 0.7f) * g.cov), res);
        }
    }
    /* Liseré clair en haut (« inner shadow » du paquet metal-fx). */
    float above = saturate(0.5f - IconShapeSD(g.p - float2(0.0f, k)) / max(U.canvas.z, 0.25f));
    float rim = g.cov * (1.0f - above) * U.metal2.z * s;
    return blend_over(f4(saturate(rim)), res);
}

FXFN float4 MatLiquid(IconGeo g)
{
    float edge = 1.0f - g.t;
    float bend = edge * edge;
    GlassLight gl = IconGlassLight(g, max(U.mat2.z, 1.0f));
    float hl = U.mat1.y * (gl.rimA + 0.45f * gl.rimB) + U.mat1.x * gl.spec + 0.75f * U.mat1.y * gl.filet;
    float caus = IconCaustic(g, U.mat1.z, 0.45f);
    if (to_int(U.material.z) == 0) {
        /* Transparence réelle : corps teinté peu opaque, bords plus denses. */
        float a = saturate(U.mat1.w + 0.55f * bend * U.mat2.y);
        float3 body = rgb(U.colA);
        float3 col = body * a + f3(hl) + body * (0.5f * caus);
        float alpha = saturate(a + 0.9f * hl + 0.3f * caus);
        return float4(col, alpha) * (g.cov * U.material.y);
    }
    float2 c0 = float2(U.geo.x, U.geo.y);
    float2 refr = -g.n2 * (U.mat0.x * bend);
    float2 q = c0 + (g.p - c0) / max(U.mat0.z, 0.5f);
    float disp = U.mat0.y;
    float3 col;
    col.x = IconBackdropAt(q + refr * (1.0f - disp)).x;
    col.y = IconBackdropAt(q + refr).y;
    col.z = IconBackdropAt(q + refr * (1.0f + disp)).z;
    col = lerp(col, rgb(U.colA), U.colA.w);
    col = col * (1.0f + U.mat0.w);
    col = col * (1.0f - 0.35f * U.mat2.y * bend);
    col = col + f3(hl) + col * caus;
    return premul(saturate(col), g.cov * U.material.y);
}

FXFN float4 MatFrosted(IconGeo g)
{
    float yy = IconYY(g.p);
    float3 tone = rgb(U.colA);
    float k = saturate(lerp(U.mat1.x, U.mat1.y, yy) * U.colA.w);
    float n = hash01((uint)g.p.x, (uint)g.p.y, (uint)U.canvas.w) - 0.5f;
    float grain = U.mat0.x * 0.07f * n;
    float ln = saturate(1.0f - abs(g.sd + 0.9f) / 0.8f);
    float hair = saturate(U.mat0.z * ln * (0.45f + 0.55f * saturate(dot(g.n2, IconLight2()) + 0.35f)));
    float sheen = saturate(U.mat0.y * 0.28f * (1.0f - smoothstep(0.0f, 0.5f, yy)) * g.t);
    if (to_int(U.material.z) == 0) {
        /* Transparence réelle : ton laiteux ou fumé en dégradé, comme le
         * verre des dossiers d'OSAI Fichiers, sans fond capturé. */
        float a = saturate(k * U.mat0.w);
        float3 col = tone * a + f3(grain * a);
        float4 res = float4(col, a);
        res = blend_over(f4(sheen * 0.8f), res);
        res = blend_over(f4(hair * 0.85f), res);
        return res * (g.cov * U.material.y);
    }
    float3 col = lerp(IconBackdropAt(g.p), tone, k);
    col = col + f3(grain);
    col = lerp(col, f3(1.0f), sheen);
    col = lerp(col, f3(1.0f), hair * 0.75f);
    return premul(saturate(col), g.cov * U.material.y);
}

FXFN float4 MatClear(IconGeo g)
{
    float edge = 1.0f - g.t;
    float bend = edge * edge;
    GlassLight gl = IconGlassLight(g, max(U.mat2.z, 1.0f));
    float hl = U.mat0.z * (gl.rimA + 0.5f * gl.rimB + gl.filet) + U.mat0.y * gl.spec;
    float caus = IconCaustic(g, U.mat0.w, 0.4f);
    float a = saturate(U.colA.w + U.mat0.x * bend);
    float3 body = lerp(rgb(U.colA), rgb(U.colB), bend);
    float3 col = body * a + f3(hl + 0.6f * caus);
    float alpha = saturate(a + 0.9f * hl + 0.5f * caus);
    return float4(col, alpha) * (g.cov * U.material.y);
}

/* ---- pictogramme ---------------------------------------------------------------------- */

/* Normale d'un relief dont la hauteur suit le masque flouté (signe +1 :
 * relief, -1 : gravure). */
FXFN float3 IconBumpNormal(float2 p, float strength)
{
    float bx = GlyphSoft(p + float2(1.0f, 0.0f)) - GlyphSoft(p - float2(1.0f, 0.0f));
    float by = GlyphSoft(p + float2(0.0f, 1.0f)) - GlyphSoft(p - float2(0.0f, 1.0f));
    return normalize(float3(-0.5f * bx * strength, -0.5f * by * strength, 1.0f));
}

FXFN float4 IconGlyph(IconGeo g, float4 plate)
{
    int style = to_int(U.glyph0.x);
    if (style == 0) return plate;
    float a = GlyphSharp(g.p) * g.cov;
    float depth = max(U.glyph0.y, 0.5f);
    float shade = U.glyph0.z;
    float2 l2 = IconLight2();
    float3 l3 = IconLight3();
    float3 pc = unpremul(plate);

    if (style == 2) {
        /* Gravé : fond du creux teinté par l'encre (rendu uniforme sous les
         * motifs chargés comme le métal), parois éclairées par le relief du
         * masque flouté, ombre portée par le bord côté lumière. */
        float3 nb = IconBumpNormal(g.p, -depth * 1.6f);
        float lit = dot(nb, l3) - l3.z;
        float inner = a * (1.0f - GlyphSoft(g.p + l2 * depth)) * shade;
        float3 floorBase = lerp(pc, rgb(U.glyphFloor), U.glyphFloor.w);
        float3 floorc = lerp(floorBase, rgb(U.glyphCol), U.glyphCol.w);
        float3 c = lerp(pc, floorc, a);
        c = c * (1.0f + 1.25f * lit) + f3(0.5f * max(lit, 0.0f));
        c = c * (1.0f - 0.6f * inner);
        return premul(saturate(c), plate.w);
    }
    if (style == 3) {
        /* Relief : surface du pictogramme à l'encre, biseau éclairé, ombre
         * portée à l'opposé de la lumière. */
        float3 nb = IconBumpNormal(g.p, depth * 1.6f);
        float lit = dot(nb, l3) - l3.z;
        float cast = (1.0f - a) * GlyphSoft(g.p + l2 * depth) * shade;
        float3 c = lerp(pc, rgb(U.glyphCol), a * U.glyphCol.w);
        c = c * (1.0f + 1.1f * lit) + f3(0.45f * max(lit, 0.0f));
        c = c * (1.0f - 0.55f * cast);
        return premul(saturate(c), max(plate.w, a));
    }

    /* Ombre douce du pictogramme sur la plaque (encre, métal, verre). */
    float drop = GlyphSoft(g.p - float2(0.0f, depth)) * shade * (1.0f - a) * g.cov;
    float4 res = blend_over(premul(rgb(U.shadowCol), saturate(drop)), plate);

    if (style == 4) {
        /* Métal sur le pictogramme (type « Text » du composant Metal). */
        float h = U.shape.y;
        float2 box_min = float2(U.geo.x - h, U.geo.y - h);
        float3 mc = metal_color(IconMetal(U.glyphMetal.x), g.p - box_min, float2(2.0f * h, 2.0f * h));
        float4 gm = premul(mc, a * U.glyphMetal.y);
        float above = GlyphSharp(g.p - float2(0.0f, 1.0f));
        gm = blend_over(f4(saturate(a * (1.0f - above) * U.glyphMetal.z * U.glyphMetal.y)), gm);
        return blend_over(gm, res);
    }
    if (style == 5) {
        /* Verre : pictogramme en relief translucide et lumineux. */
        float3 nb = IconBumpNormal(g.p, depth * 2.0f);
        float lit = dot(nb, l3) - l3.z;
        float3 body = lerp(pc, rgb(U.glyphCol), U.glyphCol.w);
        body = body * (1.0f + 0.9f * min(lit, 0.0f)) + f3(1.1f * max(lit, 0.0f));
        float above = GlyphSharp(g.p - float2(0.0f, 1.0f));
        body = lerp(body, f3(1.0f), saturate(0.6f * (1.0f - above)));
        return blend_over(premul(saturate(body), a), res);
    }
    /* Encre unie. */
    return blend_over(premul(rgb(U.glyphCol), a * U.glyphCol.w), res);
}

/* Éclat statique du métal : point le plus lumineux du bord (calculé par
 * l'hôte), comme le halo du composant Metal à l'arrêt. */
FXFN float4 IconHalo(float2 p)
{
    float4 h = U.halo0;
    if (h.z <= 0.001f) return f4(0.0f);
    float4 h2 = U.halo1;
    float2 dv = p - float2(h.x, h.y);
    float along = dot(dv, float2(h2.x, h2.y));
    float across = dot(dv, float2(-h2.y, h2.x));
    float la = max(abs(along) - h.w, 0.0f);
    float d2 = la * la + across * across;
    float s = max(h2.z, 0.05f);
    float glow = 0.385f * exp(-d2 / sq(25.8f * s)) + 0.595f * exp(-d2 / sq(15.0f * s))
               + 0.7f * exp(-d2 / sq(6.75f * s)) + 0.7f * exp(-d2 / sq(2.85f * s));
    float spark = h2.w * exp(-(sq(max(abs(along) - h.w * 0.39f, 0.0f)) + across * across) / sq(1.6f * s));
    /* Atténué vers les bords du canevas : jamais de halo coupé net. */
    float edge = min(min(p.x, p.y), min(U.canvas.x - p.x, U.canvas.x - p.y));
    float fade = smoothstep(0.0f, max(U.geo.w, 1.0f), edge);
    float4 res = premul(rgb(U.haloCol), saturate(glow * 0.32f * h.z) * fade);
    return blend_over(f4(saturate(spark * h.z * 0.5f) * fade), res);
}

FXFN float4 IconShadow(IconGeo g)
{
    float a = U.shadow0.z;
    if (a <= 0.0f) return f4(0.0f);
    float sds = IconShapeSD(g.p - float2(0.0f, U.shadow0.x));
    /* Masquée sous la plaque : une plaque translucide ne montre pas son ombre. */
    float s = blur_edge(sds, max(U.shadow0.y, 0.5f)) * a * (1.0f - g.cov);
    return premul(rgb(U.shadowCol), s);
}

FXFN float4 IconShade(float2 p0)
{
    /* Pixel art : la plaque entière est échantillonnée par blocs. */
    float2 p = fx_pixelate(p0, U.filter0.w);
    IconGeo g = IconMakeGeo(p);
    int kind = to_int(U.material.x);
    float4 plate;
    if (kind == 1) plate = MatMetal(g);
    else if (kind == 2) plate = MatLiquid(g);
    else if (kind == 3) plate = MatFrosted(g);
    else if (kind == 4) plate = MatClear(g);
    else plate = MatFlat(g);
    float4 res = IconGlyph(g, plate);
    if (kind == 1) res = blend_over(IconHalo(p), res);
    /* Filtre classique : l'icône (plaque, pictogramme, éclat), pas son ombre. */
    if (to_int(U.filter0.x) > 0 && res.w > 1e-5f)
        res = premul(fx_filter(unpremul(res), U.filter0, U.filterA, U.filterB), res.w);
    res = blend_over(res, IconShadow(g));
    /* Tramage (évite les bandes dans les dégradés du verre). */
    float d = (hash01((uint)p.x, (uint)p.y, (uint)U.canvas.w ^ 0x5bd1e995U) - 0.5f) * U.out0.y * (1.0f / 255.0f);
    res = res + float4(d, d, d, 0.0f) * res.w;
    res = saturate(res);
    return float4(min(res.x, res.w), min(res.y, res.w), min(res.z, res.w), res.w);
}

/* Ordre des octets de sortie : BGRA = QImage::Format_ARGB32_Premultiplied. */
FXFN float4 IconOutput(float4 c)
{
    return U.out0.x > 0.5f ? float4(c.z, c.y, c.x, c.w) : c;
}

#endif /* LIGT_FX_ICON_HLSLI */
