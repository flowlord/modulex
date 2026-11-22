# LIGT 2.1.0 — OSAI 22.0.0, filtres, Aléatoire

Cible : **OSAI 22.0.0** (code source d’OSAI 22 : `ThemeManager.cpp`, `Main.qml`),
format `.them` 2, `shell_major` 22, cible `osai`.

- **Conformité OSAI 22.0.0** : `shell_major` 22 et cible `osai` (nom de
  l’application depuis OSAI 22) ; option « compatible OSAI 21 et 22 »
  (`shell_major` 21, cible `osai-desktop`). Validation transcrite du nouveau
  `ThemeManager` : format 2 de `shell_major` 15 à 22, version future refusée,
  cibles `osai`, `osai-shell` et `osai-desktop`.
- **Aucun ancien nom de fichier** : seuls les 21 sous-menus `SMn` réellement
  affichés par OSAI 22 (table `iconsByAction` de `Main.qml`) sont exportés ;
  `SM1`, `SM11`, `SM14`, `SM17`, `SM26`, `SM27`, `SM28` (plus jamais lus) et
  l’alias de couleur `onAccent` (OSAI lit `accentText`) ne le sont plus. Le
  validateur signale les anciens noms ; un Them ancien importé est nettoyé.
- **Filtres classiques**, sur les icônes, le fond ou les deux : noir et blanc,
  sépia, vintage, duotone, pastel, éclatant, froid, chaud, postérisation, pixel
  art, négatif, avec intensité. Même code sur le GPU et le CPU ; couleurs
  opposées et voile de lisibilité calculés après le filtre du fond.
- **🎲 Aléatoire** (section Effets, Ctrl+R ; `--random-effects <graine>`) :
  combinaisons harmonieuses et toujours lisibles, reproductibles ; **Annuler** et
  **Tout réinitialiser**.
- **Bouton ↺ à côté de chaque réglage** : retour à la valeur par défaut.
- **Windows** : Qt MSVC trouvé automatiquement sous `C:\Qt` (plus besoin de
  `CMAKE_PREFIX_PATH`) ; message clair si seul Qt MinGW est installé ;
  bibliothèques Qt copiées à côté de `LIGT.exe` et `ligt-cli.exe` après chaque
  construction (plus d’erreur « Qt6Widgets.dll introuvable ») ; tests lancés
  avec les DLL de Qt sans modifier le `PATH`.
- Test d’acceptation par le `ThemeManager` d’OSAI 22.0.0 (version lue dans le
  code source fourni) ; parité Direct3D 11 / CPU étendue aux filtres.

# LIGT 2.0.0 — refonte complète (ex-Modulex)

Cible : **OSAI 22** (branche OSAI-22, bureau 21.0.0), format `.them` 2,
`shell_major` 21.

- Nouvelle application Windows 10/11 x64 (Qt 6 Widgets) et `ligt-cli`.
- Rendu des effets sur carte graphique : shaders de calcul HLSL, Direct3D 11,
  adaptateur « haute performance », repli WARP puis CPU ; shaders précompilés par
  `fxc` ou mis en cache disque ; textures réutilisées ; un aller-retour GPU par
  lot d’icônes.
- Dialecte commun HLSL/C++ : le même code d’effet s’exécute sur le GPU et dans
  le rendu CPU de référence des tests.
- Système automatique de couleurs opposées : analyse du fond là où OSAI écrit,
  polarité, accent opposé à la teinte dominante (ou harmonie), 25 règles de
  contraste fidèles au QML d’OSAI, voile de lisibilité, couleurs épinglées
  corrigées au minimum, niveaux AA/AAA.
- Effets du Studio des effets sans animation : métal (composant Metal d’osai-ui,
  types Badge, Bouton et Plein, couleurs Chromatique, Argent, Or, teinte du
  thème), verre liquide, verre givré (lait ou fumé), verre transparent, plat.
- Icônes arrondies (squircle, carré arrondi, cercle), 37 pictogrammes originaux,
  import SVG/PNG, encre opposée automatique (≥ 3:1), ombres et biseau.
- Toutes les icônes lues par OSAI 22 : 10 catégories obligatoires, eXplorer,
  Agent statique (désactivé par défaut pour garder l’icône animée native),
  9 icônes d’interface, sous-menus SM1–SM28 sans SM11, logo facultatif.
- Générateur d’aperçu fidèle : XMB (Paramètres, Alimentation, Utilisateur),
  dialogue, notifications, galerie des Them, planche d’icônes, carte de
  lisibilité ; vignette de galerie intégrée au paquet. Textes dessinés avec la
  police d’OSAI (Ubuntu 0.83, Ubuntu Font Licence 1.0), intégrée à LIGT.
- Fonds : import (recadrage 16:9, point focal, zoom) ou génération (dégradé,
  aurore, métal liquide, bulles de verre) ; réglages d’image.
- Paquets reproductibles (même projet → même SHA-256), ZIP strict, validation
  selon les règles exactes du `ThemeManager` d’OSAI avant écriture atomique.
- Projet joint (`ligt/recipe.json`) pour rouvrir un Them ; import de Them
  existants.
- Tests : couleurs et solveur, ZIP/Deflate, validation (dont les archives
  malveillantes du test d’OSAI), rendu des matières, export/import, shaders HLSL,
  parité Direct3D 11/CPU (Windows), acceptation par le `ThemeManager` d’OSAI.
