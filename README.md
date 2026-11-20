# LIGT — Logiciel Interne Générateur de Thèmes OSAI

LIGT (anciennement **Modulex**) crée les **Them** d’OSAI : des paquets `.them`
prêts à installer, conformes au format d’**OSAI 22** (branche OSAI-22, bureau
21.0.0), avec un fond d’écran, une palette lisible et un jeu complet d’icônes
arrondies à effets. LIGT 2 est une refonte complète : nouveau moteur de rendu
sur carte graphique, système automatique de couleurs opposées, effets du
Studio des effets et générateur d’aperçu fidèle au bureau.

Application **Windows 10/11 x64** (Qt 6, Direct3D 11). Langue : français.

![Aperçus de Them générés par LIGT](docs/apercus.jpg)

## Ce que fait LIGT

| Fonction | Détail |
|---|---|
| **Conformité OSAI 22** | Manifeste `format_version 2`, `shell_major 21`, cible `osai-desktop` ; 10 icônes obligatoires (dont `system`), catégories facultatives, icônes d’interface, sous-menus `SM1`–`SM28` (sans `SM11`), aperçu de galerie, 12 couleurs au format Qt `#RRGGBB`/`#AARRGGBB`. Chaque paquet est **validé avec les règles exactes du `ThemeManager` d’OSAI** avant d’être écrit (ZIP sans ZIP64, noms portables, limites 100/150 Mio, 256 entrées, `theme.json` ≤ 64 Kio…). |
| **Couleurs opposées automatiques** | Le fond est analysé là où OSAI écrit (liste du XMB, nom de catégorie, barre d’état). Les textes sont placés à l’opposé du fond en clarté, l’accent à l’opposé de sa teinte dominante (ou selon l’harmonie choisie). 25 règles de contraste reproduisent les usages réels du QML d’OSAI ; si le texte seul ne suffit pas, un **voile de lisibilité** est intégré au fond. Les couleurs choisies à la main restent épinglées et sont corrigées au minimum si elles deviennent illisibles. Voir [docs/COULEURS.md](docs/COULEURS.md). |
| **Effets du Studio** (sans icône animée) | **Métal** : motif « liquid metal » du composant Metal d’osai-ui (Studio des effets), types Badge, Bouton (anneau) et Plein, couleurs Chromatique, Argent, Or ou teinte du thème, image figée. **Verre liquide** (réfraction du fond, dispersion, reflets), **verre givré** (flou, lait ou fumé comme les dossiers d’OSAI Fichiers), **verre transparent**, et **plat dégradé**. Voir [docs/EFFETS.md](docs/EFFETS.md). |
| **Icônes arrondies** | Squircle (angles continus), carré arrondi ou cercle ; 37 pictogrammes originaux ; import SVG/PNG ; encre « opposée » choisie pour un contraste ≥ 3:1 sur la plaque ; ombre, biseau, éclairage réglables. |
| **Générateur d’aperçu** | Reproduction du bureau d’OSAI aux positions exactes du QML (XMB, liste, plaque de sélection, barre d’état, textes en relief, fond en *Fit* ou *Crop* selon la polarité), avec la police d’OSAI (**Ubuntu**, intégrée à LIGT : rendu identique sur tout poste Windows) : Paramètres, Alimentation, Utilisateur, dialogue, notifications, galerie des Them, planche d’icônes et **carte de lisibilité**. L’aperçu de la galerie est intégré au paquet. |
| **GPU** | Shaders de calcul HLSL exécutés par **Direct3D 11** sur la carte la plus performante (DXGI « haute performance », GPU dédié des portables), repli **WARP** (rasteriseur logiciel de Windows, même HLSL), puis CPU. |
| **Économie de CPU** | Rien ne tourne au repos ; rendu dans un thread à basse priorité ; demandes fusionnées (seule la dernière est rendue, les périmées sont abandonnées) ; caches par étape (fond, analyse, palette, icône) ; textures GPU réutilisées ; un seul aller-retour GPU par lot d’icônes ; shaders précompilés par `fxc`. |

### Pourquoi Direct3D 11 plutôt que CUDA

CUDA ne fonctionne que sur les cartes NVIDIA et impose son environnement
d’exécution. Les shaders de calcul Direct3D 11 tournent sur toutes les cartes
Windows (NVIDIA, AMD, Intel, Qualcomm), sans dépendance à installer
(`d3d11.dll` fait partie de Windows), et retombent sur WARP quand aucune carte
n’est disponible (machine virtuelle, serveur). Pour des effets d’image de
cette taille, le gain de CUDA serait nul.

## Utilisation

![Interface de LIGT : onglet Couleurs et aperçu du bureau d’OSAI](docs/interface.jpg)

1. **Them** : nom, identifiant (2 à 64 caractères `a-z0-9._-`), auteur ; importer
   une image ou choisir un fond généré (dégradé, aurore, métal liquide, bulles).
2. **Couleurs** : polarité automatique, harmonie, niveau AA/AAA. Le tableau
   indique chaque contraste mesuré ; « Choisir… » épingle une couleur, « Auto »
   la rend au système de couleurs opposées.
3. **Effets** : forme, matière, lumière, pictogramme, ombre.
4. **Icônes** : remplacer un pictogramme (intégré, SVG, PNG) ; logo facultatif.
5. **Export** : définitions, puis **Exporter le Them** (Ctrl+E). Le rapport de
   validation OSAI 22 s’affiche ; installer le fichier dans
   `~/.local/share/osai/themes/` (ou `themes/` du kit) puis
   Paramètres → Recharger les Them.

Un `.them` exporté contient aussi `ligt/recipe.json` (désactivable) : il se
rouvre dans LIGT pour être modifié. Un Them quelconque s’ouvre aussi : couleurs
épinglées, fond et icônes conservés tels quels.

### Ligne de commande

```bat
ligt-cli build presets\metal-studio.ligt.json -o metal-studio.them
ligt-cli validate metal-studio.them
ligt-cli preview presets\givre-clair.ligt.json -o apercu.png --scene legibility --size 1920x1080
ligt-cli palette presets\aurore-verre-liquide.ligt.json
ligt-cli build --set id=bleu-nuit --set "name=Bleu nuit" --set wallpaper=fond.jpg --set material=frosted -o bleu-nuit.them
ligt-cli params
ligt-cli info
```

`--renderer auto|eco|warp|cpu` choisit le moteur ; `--set clé=valeur` accepte
tous les réglages (`ligt-cli params`), plus `id`, `name`, `author`, `wallpaper`,
`logo` et `pin.<jeton>=#RRGGBB`. L’application accepte aussi `--renderer` et un
fichier à ouvrir ; `LIGT.exe --smoke-test capture.png` rend un aperçu, capture
la fenêtre et chaque onglet, puis quitte (utilisé par la CI).

## Construire (Windows)

Prérequis : Visual Studio 2022 (C++), CMake ≥ 3.21, Ninja, Qt ≥ 6.5 (testé avec
6.8 LTS, module `qtimageformats` pour lire le WebP). Depuis une invite
« x64 Native Tools » :

```bat
cmake --preset windows-release -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build --preset windows-release
ctest --preset windows-release
pwsh tools\package-windows.ps1
```

Les exécutables sont produits dans `build\windows-release\bin\` (`LIGT.exe`,
`ligt-cli.exe`, tests). Le paquet (`dist\LIGT-<version>-windows-x64.zip`) se
décompresse et se lance tel quel ; si Windows signale `VCRUNTIME140.dll`
manquant, installer le `vc_redist.x64.exe` fourni. `fxc.exe` (Windows SDK) précompile les shaders ; sans lui, ils sont compilés au
premier lancement par `d3dcompiler_47.dll` puis gardés en cache dans
`%LOCALAPPDATA%\LIGT\ShaderCache`. La CI GitHub Actions
(`.github/workflows/windows.yml`) construit, teste (dont la parité
Direct3D 11 WARP / CPU), lance un test de fumée de l’application, construit un
Them d’exemple et publie le paquet.

Le cœur et les tests se construisent aussi hors Windows, pour le développement
uniquement (`cmake --preset dev-linux`, rendu CPU, aucune accélération GPU).
Avec `-DLIGT_OSAI_SRC=<kit OSAI 22>/src`, le test `tst_osai_acceptance` compile
le **vrai** `ThemeManager.cpp` d’OSAI et y installe les Them produits.

## Organisation

| Dossier | Contenu |
|---|---|
| `src/fx/` | Effets en **dialecte commun HLSL/C++** : un seul code exécuté par le GPU et par le C++ de référence. |
| `src/core/` | Couleurs, analyse du fond, solveur de couleurs opposées, pictogrammes, icônes, fonds, aperçu, ZIP, validation OSAI 22, export/import. |
| `src/gpu/` | Moteur Direct3D 11 (sans Qt) et son adaptateur. |
| `src/render/` | Choix du moteur : GPU → WARP → CPU. |
| `src/app/` | Application `LIGT.exe` (Qt Widgets). |
| `src/cli/` | `ligt-cli.exe`. |
| `tests/` | Qt Test, validation des shaders, parité GPU/CPU, acceptation OSAI. |
| `presets/` | Projets d’exemple. |
| `resources/fonts/` | Police d’OSAI pour l’aperçu (Ubuntu 0.83, Ubuntu Font Licence 1.0). |
| `licenses/` | Textes des licences de tiers (copiés dans le paquet). |
| `docs/` | Architecture, couleurs, effets. |

Voir [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [VALIDATION.md](VALIDATION.md),
[CHANGELOG.md](CHANGELOG.md) et [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
Licence de LIGT : usage interne OSAI, à valider (comme osai-ui).
