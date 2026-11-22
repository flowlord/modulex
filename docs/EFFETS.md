# Effets des icônes

Toutes les icônes sont statiques (PNG) : aucun effet n’est animé. Une icône se
compose d’une ombre portée, d’une **plaque** arrondie (matière) et d’un
**pictogramme** (style). Le canevas est carré (256, 512 ou 1024 px ; OSAI
affiche les catégories à 92 px et les listes à 40 px).

## Formes

Squircle (superellipse d’exposant 3 à 8, angles continus), carré arrondi ou
cercle, définis par des distances signées analytiques ; biseau en quart de
cercle dont la normale sert à l’éclairage, au verre et aux reflets.

## Matières

| Matière | Rendu |
|---|---|
| **Métal** | Motif « liquid metal » du composant **Metal** d’osai-ui (Studio des effets), transcrit fidèlement : préréglages Chromatique, Argent, Or (variantes claires et sombres du Studio) ou teinte du thème en « color burn ». Types : **Badge** (cœur clair sous le pictogramme et lueur interne, calques du type Badge), **Bouton** (anneau de métal autour d’une plaque sombre, pictogramme métal, comme le type Circle button) et **Plein** (motif sur toute la plaque, pictogramme gravé). Liseré supérieur et éclat statique au point le plus lumineux du bord, comme le halo du composant à l’arrêt. Instant figé du motif réglable. |
| **Verre liquide** | Réfraction du fond près des bords (profil du biseau), grossissement, dispersion chromatique, teinte, reflets spéculaires, liseré côté lumière et reflet interne opposé, caustique. |
| **Verre givré** | Fond fortement flouté, ton lait (clair) ou fumé (sombre) en dégradé, repris du verre des dossiers d’OSAI Fichiers, grain, reflet supérieur et liseré d’un pixel. |
| **Verre transparent** | Corps presque invisible, bords plus denses, liserés et spéculaire : le vrai fond d’OSAI reste visible. |
| **Plat dégradé** | Dégradé vertical, brillance, liseré et ombrage du biseau. |

### Fond vu à travers le verre

Une icône PNG ne peut pas lire l’écran d’OSAI : pour le verre liquide et givré,
LIGT **capture** le fond du Them derrière la position de l’icône dans le XMB et
l’intègre à l’icône. En mode **adaptatif** (défaut), la capture est mélangée à la
moyenne de la rangée : les icônes de catégorie se déplaçant horizontalement, le
verre reste juste quelle que soit leur position. Les petites icônes de liste,
qui défilent verticalement, utilisent la **transparence réelle** (réglable).

## Pictogrammes

37 dessins originaux (grille 24 × 24) ou fichier SVG/PNG importé (un PNG sans
transparence est lu par sa luminance). Styles : encre (avec ombre douce), gravé
(fond du creux teinté et uniformisé, parois éclairées), relief, métal (type
« Text » du composant Metal), verre. Le style automatique choisit l’encre, sauf
pour le métal (selon le type). L’encre automatique est la couleur **opposée** à
la plaque.

## Fonds générés

Dégradé (avec halo derrière la sélection du XMB), aurore, métal liquide agrandi
et bulles de verre, dans une teinte réglable (264° : bleu d’OSAI). Réglages
d’image : luminosité (en lumière linéaire), contraste, saturation, teinte,
vignette, grain ; tramage systématique contre les bandes.

## Filtres classiques

Famille de filtres classiques, en remplacement des filtres de l’ancien Modulex
(son code n’était pas disponible : liste à ajuster si besoin). Appliqués après les effets, en image fixe, sur les icônes, le fond ou les
deux, avec une intensité de 0 à 100 % :

| Filtre | Rendu |
|---|---|
| Noir et blanc | Luminance, contraste légèrement relevé. |
| Sépia | Matrice sépia classique. |
| Vintage | Couleurs passées, noirs relevés, lumières chaudes et ombres froides. |
| Duotone | Ombres et lumières dans deux couleurs choisies (indigo et pêche par défaut, opposées). |
| Pastel | Plus clair, moins saturé. |
| Éclatant | Saturation et contraste renforcés. |
| Froid, Chaud | Température de couleur. |
| Postérisation | 2 à 8 niveaux par couleur, en aplats. |
| Pixel art | Échantillonnage par blocs (côté en % de l’icône ; quart de % de la hauteur du fond). |
| Négatif | Couleurs inversées. |

Le filtre du fond est appliqué **avant** l’analyse du fond : les couleurs
opposées, les contrastes mesurés et le voile de lisibilité sont calculés sur le
fond filtré (un négatif bascule ainsi le thème en clair). Le voile est appliqué
après le filtre et sans blocs : la lisibilité reste garantie. L’ombre portée des
icônes n’est pas filtrée. Quand le filtre vise les icônes **et** le fond, le
verre capturé lit le fond non filtré, que le filtre de l’icône transforme
ensuite : le fond vu à travers le verre n’est jamais filtré deux fois.

Le même code (`fx_filter`, `fx_pixelate` dans `src/fx/fx_common.hlsli`)
s’exécute sur le GPU et dans le rendu CPU de référence ; la parité
Direct3D 11 / CPU est vérifiée avec et sans filtre.

## Aléatoire et réinitialisation

**🎲 Aléatoire** (section Effets, Ctrl+R ; `--random-effects <graine>` en ligne
de commande) tire une combinaison de forme, matière, lumière, pictogramme,
ombre et filtre dans des plages choisies pour rester harmonieuses : lumière
toujours venue du haut, pictogramme toujours lisible (styles encre, gravé ou
relief, encre opposée automatique), filtre dans 40 % des cas, sur les icônes
seulement. Les couleurs, le fond, l’export et le mode du verre sont conservés.
Le tirage ne dépend que de la graine (même graine, même résultat sur toutes les
machines). **Annuler** revient aux effets précédents ; **Tout réinitialiser**
remet la section à ses valeurs par défaut ; le bouton **↺** de chaque réglage le
remet seul à sa valeur par défaut (il est grisé tant que le réglage n’a pas
changé).
