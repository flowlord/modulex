# Architecture de LIGT 2

## Chaîne de rendu

```
Projet (Recipe : réglages, couleurs épinglées, fichiers)
  │
  ├─ Fond de travail 960 × 540 (filtre compris), sans voile ──► Analyse (zones du XMB, OKLab)
  │                                               │
  │                                               ▼
  │                                  Solveur de couleurs opposées
  │                                  (12 jetons, 25 règles, voile)
  │                                               │
  ├─ Fond final (voile compris, 16:9) ◄───────────┤
  ├─ Icônes : plan (forme, matière, encre opposée, fond capturé) ──► rendu groupé
  └─ Aperçu : composition QPainter aux positions du QML d’OSAI
                                                  │
Export : fond JPEG/PNG + aperçu + icônes PNG + theme.json (+ ligt/) ─► ZIP strict
         ─► validation OSAI 22 (règles du ThemeManager) ─► écriture atomique
```

`ThemeEngine` met chaque étape en cache selon ses seules entrées : modifier une
ombre ne relance ni l’analyse du fond ni la palette ; une icône inchangée n’est
pas recalculée. `RenderService` exécute tout dans un thread de basse priorité,
fusionne les demandes (seule la plus récente est rendue) et abandonne une
demande dépassée entre deux étapes.

## Dialecte commun HLSL / C++

Les effets (`src/fx/*.hlsli`) sont écrits une seule fois dans un sous-ensemble
commun au HLSL (shaders de calcul `cs_5_0`) et au C++20 :

- types `float2/3/4`, intrinsèques HLSL (`lerp`, `saturate`, `smoothstep`,
  `frac`…) fournis côté C++ par `fx_cpp.h` ;
- composantes `.x .y .z .w` seulement (pas de swizzle) ; `rgb(v)`, `f3(s)`… ;
- mots-clés `FXFN`, `FX_CONST`, `FX_UNROLL` définis différemment pour chaque
  langage ;
- paramètres partagés (`fx_params.h`) composés uniquement de `float4` : la
  disposition du tampon constant HLSL est identique à la structure C++ ;
- hachage entier et bruit simplex à arithmétique exacte : mêmes motifs sur
  toutes les cartes et sur le CPU (pas de `frac(sin(x))`).

Côté HLSL, `cs_icon.hlsl` déclare le tampon constant `U`, les textures et les
échantillonneurs, puis inclut `fx_icon.hlsli`. Côté C++, `CpuKernels.h` inclut
le **même fichier** à l’intérieur d’une structure : les fonctions deviennent des
méthodes qui voient `U` et les échantillonneurs comme des globales HLSL.

Contrôles : `glslangValidator` compile les trois shaders (tests `hlsl_*`),
`fxc` les compile pendant la construction Windows, et `tst_d3d11_parity`
compare pixel par pixel Direct3D 11 (WARP en CI) et le C++.

## Moteur Direct3D 11 (`src/gpu`)

- Adaptateur : `IDXGIFactory6::EnumAdapterByGpuPreference` (haute performance
  ou économie d’énergie), sinon premier adaptateur matériel, sinon WARP.
  L’exécutable exporte aussi `NvOptimusEnablement` et
  `AmdPowerXpressRequestHighPerformance`.
- Shaders : précompilés par `fxc` (en-têtes générés) ou compilés une fois par
  `d3dcompiler_47.dll` avec les sources embarquées, puis mis en cache disque.
- Icônes : par travail, flou séparable du masque (2 passes `CSBlur`), puis
  `CSIcon` ; toutes les icônes d’un lot sont soumises avant la première
  relecture (une seule attente GPU). Textures réutilisées d’un rendu à l’autre.
- Fonds : texture source `R8G8B8A8_UNORM_SRGB` avec chaîne de mips
  (`GenerateMips`) : la réduction d’une photo 8K en 1080p est filtrée en
  lumière linéaire ; `CSWall` applique réglages, générateurs et voile.
- Sortie directement en BGRA prémultiplié (`QImage::Format_ARGB32_Premultiplied`) :
  aucune conversion CPU après relecture.
- Perte du périphérique : bascule automatique sur le CPU, sans interrompre
  l’application.

## Fidélité à OSAI 22

`OsaiFormat.h` et `Xmb.h` reprennent les constantes du kit :
`ThemeManager.cpp` (limites, identifiant, versions, icônes, correspondance
`SMn`), `XmbBar.qml` (`catSelX = 0,27 W`, `baseY = 0,395 H`, espacement
132–166 px, ligne sélectionnée à `baseY + max(138, 0,205 H)`, pas de 58 px,
fondu des lignes), `XmbCategory.qml` (icône 92 px, inactives 57 px à 48 %),
`XmbItem.qml` (plaque 47 px, rayon 8, textes 22/17/13 px),
`LegacyBackground.qml` (Fit en thème clair, Crop en thème sombre),
`Theme.qml` (`light` = luminance de `surface` > 0,5 ; plaque rendue
translucide si trop proche du texte ; police `Ubuntu`) et `StatusBar.qml`.
La police Ubuntu 0.83 (Regular, Medium, Bold) est intégrée comme ressource Qt
(`resources/fonts/ubuntu/`) et enregistrée au démarrage
(`installPreviewFonts()`) : l’aperçu ne dépend pas des polices du poste, et le
`DemiBold` du QML d’OSAI est servi par le fichier Medium, sans gras synthétique.
Les formules étant celles d’OSAI, l’aperçu en montre aussi les particularités :
la deuxième ligne au-dessus de la sélection (estompée à environ 23 % quand elle
est grisée) passe sous le nom de la catégorie, exactement comme dans le XMB.

Depuis OSAI 22.0.0, seuls les sous-menus de la table `iconsByAction` de
`Main.qml` sont affichés : `OsaiFormat.h` en tient la liste (`usedSubmenus`,
`readIconKeys`), LIGT n’exporte rien d’autre et signale les anciens noms.

`ThemeValidator` transcrit `zipFiles()` et `inspectPackage()` règle par règle ;
`tst_osai_acceptance` installe les Them produits dans le `ThemeManager` original.
