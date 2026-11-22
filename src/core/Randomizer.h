// Randomizer.h — bouton « Aléatoire » de la section Effets : tire une
// combinaison harmonieuse de forme, matière, lumière, pictogramme, ombre et
// filtre. Les plages sont choisies pour rester belles (jamais d'extrêmes) ;
// la lisibilité du pictogramme reste garantie par l'encre opposée automatique.
// Le tirage dépend uniquement de la graine : même graine, même résultat, sur
// Windows comme ailleurs (générateur propre, sans std::*_distribution).
#pragma once

#include "Params.h"

#include <QStringList>

namespace ligt {

// Groupes de réglages de la section Effets.
const QStringList &effectGroups();

// Copie de `current` dont les réglages d'effets sont tirés au hasard ; les
// autres (couleurs, fond, export) sont conservés.
ParamValues randomizeEffects(const ParamValues &current, quint64 seed);

// Copie de `current` dont les réglages des groupes donnés reprennent leur
// valeur par défaut.
ParamValues resetGroups(const ParamValues &current, const QStringList &groups);

} // namespace ligt
