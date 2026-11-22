// Filters.h — filtres classiques (en remplacement de ceux de l'ancien Modulex,
// dont le code n'était pas disponible) : noir et blanc,
// sépia, vintage, duotone, pastel, éclatant, froid, chaud, postérisation, pixel
// art et négatif. Le calcul est dans fx_filter (dialecte commun HLSL/C++) ; ici,
// la traduction des réglages en paramètres des noyaux, pour les icônes et pour
// le fond d'écran.
#pragma once

#include "Params.h"
#include "fx_params.h"

#include <QStringList>

namespace ligt {

enum class FilterTarget { Icons, Wallpaper };

struct FilterSpec {
    bool active = false;
    fx::float4 f0{0.0f, 0.0f, 0.0f, 0.0f}; // mode, quantité, niveaux, taille des blocs (px)
    fx::float4 dark{0.0f, 0.0f, 0.0f, 1.0f};
    fx::float4 light{1.0f, 1.0f, 1.0f, 1.0f};
};

// Clés des filtres, dans l'ordre des modes de fx_filter (0 : « none »).
const QStringList &filterKeys();

// referencePx : côté de l'icône, ou hauteur du fond d'écran (px).
FilterSpec filterSpec(const ParamValues &p, FilterTarget target, float referencePx);
bool filterActive(const ParamValues &p, FilterTarget target);

} // namespace ligt
