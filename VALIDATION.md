# Validation LIGT 2.0.0 (20 novembre 2026)

## Exécuté

Environnement : Ubuntu 24.04, GCC 13.3, Qt 6.4.2, construction de développement
hors Windows (`LIGT_DEV_ALLOW_NON_WINDOWS`, rendu CPU de référence), 4 cœurs.

- Construction complète (cœur, CLI, application, tests) en Debug et Release :
  aucun avertissement avec `-Wall -Wextra -Wpedantic`.
- `tst_core` : 16 cas réussis — sRGB, OKLab et gamut, contraste WCAG (#777 sur
  blanc = 4,48:1), format Qt `#AARRGGBB`, règle `readablePlate` de Theme.qml,
  solveur sur fonds sombre, clair, rayé (voile automatique obligatoire) et
  coloré (accent opposé à plus de 150°), niveau AAA, couleurs épinglées
  corrigées ou conservées, réglages et projets JSON, règles d’identifiant.
- `tst_package` : 29 cas réussis — Deflate (vecteurs zlib dynamiques, fixes,
  stockés, mixtes ; refus d’une taille dépassée), CRC-32, refus par `ZipWriter`
  de ce qu’OSAI refuse, archive minimale et archive « Compresser » acceptées,
  `shell_major` 15/19/21 acceptés et 22 refusé, icône `system` obligatoire, les
  7 archives malveillantes du test d’OSAI (traversée, lien, manifeste en double,
  taille annoncée, joker, chemin absolu, antislash) plus identifiant réservé et
  manifeste mal placé refusés, cinq matières rendues (déterminisme, coins
  transparents, encre ≥ 3:1), quatre générateurs de fond, export complet validé
  et **reproductible** (même SHA-256), réimport du projet joint, import d’un Them
  quelconque.
- `tst_osai_acceptance` : 7 cas réussis — le **vrai** `ThemeManager.cpp` et
  `CommandRunner.cpp` du kit OSAI-22 fourni sont compilés tels quels ; cinq Them
  LIGT (verre liquide, métal, givré clair, transparent, plat clair) sont
  installés, activés, exposent exactement les 12 couleurs produites, servent les
  47 icônes depuis le paquet, le fond et l’aperçu de galerie.
- `hlsl_cs_icon`, `hlsl_cs_wall`, `hlsl_cs_blur` : les shaders compilent avec
  le frontal HLSL de glslang 15.1.
- Les 5 projets de `presets/` produisent des Them conformes (0 avertissement),
  2,6 à 5,2 Mo ; `unzip -t` et `zipfile` (Python) relisent les archives sans
  erreur.
- Moteur Direct3D 11 (`D3D11Engine.cpp`) et test de parité GPU/CPU compilés pour
  Windows x64 par mingw-w64 (GCC 13, `-Wall -Wextra -Werror`).
- Application : test de fumée hors écran (`--smoke-test`) réussi, avec et sans
  projet ouvert ; aperçu rendu, palette, contrastes et icônes affichés.
- Rendu CPU de référence (3 threads, ce conteneur) : un Them complet (fond
  1920 × 1080, 47 icônes 512/256 px, aperçu, validation) en 14 s environ.

## Préparé mais non exécuté ici

- **Exécution Direct3D 11** (GPU et WARP) : Wine ne démarre pas dans ce
  conteneur. Le test `tst_d3d11_parity_warp` compare Direct3D 11 (WARP) et le
  C++ de référence pixel par pixel (tolérance 3/255) ; il est lancé par la CI
  Windows.
- **Construction MSVC + Qt 6.8 sous Windows**, précompilation `fxc`, test de
  fumée de `LIGT.exe`, Them d’exemple en WARP et paquet `windeployqt` : décrits
  dans `.github/workflows/windows.yml`, non exécutés ici.
- Mesures de performance sur carte graphique réelle.
- Installation sur une machine OSAI réelle et affichage dans une session OSAI
  (l’acceptation a été vérifiée par le code du `ThemeManager`, pas par l’écran).
- La police d’OSAI (Ubuntu) n’est pas installée ici : l’aperçu a utilisé
  DejaVu Sans ; sous Windows, Ubuntu si installée, sinon Segoe UI.
