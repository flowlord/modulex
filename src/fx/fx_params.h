/* fx_params.h — paramètres des noyaux, partagés tels quels entre le HLSL
 * (tampons constants) et le C++ (CPU de référence, moteur Direct3D 11).
 *
 * Uniquement des float4 : la disposition du tampon constant HLSL (registres
 * de 16 octets) est alors identique à celle de la structure C++, sans règle
 * d'empaquetage à respecter. Les valeurs entières (modes, types) sont
 * stockées en flottant et relues avec (int)(v + 0.5f).
 */
#ifndef LIGT_FX_PARAMS_H
#define LIGT_FX_PARAMS_H

#ifdef __cplusplus
#include "fx_cpp.h"
namespace ligt::fx {
#endif

/* ---- Icônes ---------------------------------------------------------------
 * Toutes les longueurs sont en pixels du canevas carré de l'icône (S × S),
 * origine en haut à gauche, centre du premier pixel en (0.5, 0.5). */
struct IconParams {
    float4 canvas;      /* x S, y 1/S, z largeur d'anticrénelage, w graine */
    float4 shape;       /* x forme (0 squircle, 1 carré arrondi, 2 cercle), y demi-côté h, z rayon d'angle, w exposant n */
    float4 geo;         /* x,y centre de la plaque, z largeur du biseau, w marge du canevas (px) */
    float4 light;       /* x,y direction 2D vers la lumière (écran, y vers le bas), z sin(élévation), w cos(élévation) */
    float4 material;    /* x matière (0 plat, 1 métal, 2 verre liquide, 3 verre givré, 4 verre clair), y opacité, z fond (0 transparent, 1 capturé, 2 synthétique), w (libre) */
    float4 colA;        /* couleur A (sRGB) + quantité/alpha selon la matière */
    float4 colB;        /* couleur B (sRGB) + alpha */
    float4 mat0;        /* paramètres de matière, voir fx_icon.hlsli */
    float4 mat1;
    float4 mat2;
    float4 metal0;      /* motif métal : répétition, douceur, décalage rouge, décalage bleu */
    float4 metal1;      /* distorsion, contour, angle (degrés), temps (phase figée) */
    float4 metal2;      /* x côté du motif (px), y force, z liseré, w type (0 plein, 1 badge, 2 anneau) */
    float4 metalTint;   /* teinte « color burn » : rgb + quantité */
    float4 metalBadge;  /* type Badge : taille du cœur, cœur plein, rampe, force du cœur */
    float4 metalRing;   /* x dégradé du haut, y lueur interne, z largeur de l'anneau (px), w échelle (px du Studio → canevas) */
    float4 halo0;       /* éclat statique : x, y, opacité, demi-longueur */
    float4 halo1;       /* tangente x, y, échelle, étincelle */
    float4 haloCol;     /* rgb de l'éclat */
    float4 glyph0;      /* x style (0 aucun, 1 encre, 2 gravé, 3 relief, 4 métal, 5 verre), y profondeur (px), z ombre, w (libre) */
    float4 glyphCol;    /* encre du pictogramme (sRGB, alpha) */
    float4 glyphMetal;  /* motif métal du pictogramme : x côté du motif (px), y force, z liseré, w (libre) */
    float4 glyphFloor;  /* gravure : couleur moyenne de la plaque (rgb) + uniformisation du fond du creux */
    float4 shadow0;     /* ombre portée : x décalage vertical, y sigma, z opacité, w (libre) */
    float4 shadowCol;   /* couleur de l'ombre */
    float4 backdrop0;   /* uv = p * xy + zw (fond capturé) */
    float4 synthTop;    /* fond synthétique, haut */
    float4 synthBottom; /* fond synthétique, bas */
    float4 out0;        /* x sortie BGRA (1) ou RGBA (0), y tramage (1/255), z,w (libres) */
    float4 filter0;     /* filtre classique : x mode, y quantité, z niveaux, w taille des blocs (px), voir fx_filter */
    float4 filterA;     /* duotone : couleur des ombres (sRGB) */
    float4 filterB;     /* duotone : couleur des lumières (sRGB) */
};

/* ---- Fonds d'écran ---------------------------------------------------------- */
struct WallParams {
    float4 size;        /* largeur, hauteur, 1/largeur, 1/hauteur (sortie) */
    float4 source;      /* x niveau de mip à lire, y,z,w (libres) */
    float4 adjust;      /* luminosité, contraste, saturation, flou artistique */
    float4 tint;        /* rgb + quantité */
    float4 scrim;       /* x quantité du voile de lisibilité, y,z,w géométrie (voir fx_common) */
    float4 scrimCol;    /* rgb du voile */
    float4 fx;          /* x vignette, y grain, z graine, w mode (0 image, 1 dégradé, 2 aurore, 3 métal, 4 bulles de verre) */
    float4 genA;        /* couleurs du générateur */
    float4 genB;
    float4 genC;
    float4 genD;
    float4 gen0;        /* angle (degrés), échelle, douceur, intensité */
    float4 metal0;      /* motif métal du générateur (voir IconParams) */
    float4 metal1;
    float4 metalTint;
    float4 out0;        /* x sortie BGRA, y tramage (1/255), z,w (libres) */
    float4 filter0;     /* filtre classique (voir IconParams) */
    float4 filterA;
    float4 filterB;
};

/* ---- Flou gaussien séparable -------------------------------------------- */
struct BlurParams {
    float4 b0;          /* x sigma (px), y rayon (px), z horizontal (1) ou vertical (0), w (libre) */
    float4 b1;          /* x largeur, y hauteur, z,w (libres) */
};

#ifdef __cplusplus
static_assert(sizeof(IconParams) % 16 == 0, "IconParams : multiple de 16 octets");
static_assert(sizeof(WallParams) % 16 == 0, "WallParams : multiple de 16 octets");
static_assert(sizeof(BlurParams) % 16 == 0, "BlurParams : multiple de 16 octets");
} /* namespace ligt::fx */
#endif

#endif /* LIGT_FX_PARAMS_H */
