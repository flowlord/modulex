# Notices de tiers

LIGT est écrit pour OSAI. Les éléments suivants en dérivent ou l’accompagnent.

## Paper Shaders — `liquidMetal` (Apache License 2.0), via `metal-fx` (MIT) et osai-ui

Le motif de métal liquide de LIGT (`src/fx/fx_common.hlsli` : `metal_field`,
`metal_channel`, `metal_color`) et la composition du métal des icônes
(`src/fx/fx_icon.hlsli` : liseré, éclat, calques du type Badge) sont transcrits
du composant **Metal** d’osai-ui (OSAI 22, `src/osai-ui/shaders/metal/metal.fx`
et `src/components/metal.c`), lui-même porté du paquet MIT `metal-fx`
(Jakub Antalik), qui embarque le shader `liquidMetal` de Paper Design.

Modifications : réécriture dans le dialecte commun HLSL/C++ de LIGT ; image
figée (temps constant, aucune animation) ; application à une plaque d’icône
(types plein, Badge et anneau), éclat statique placé au point le plus lumineux
du bord et atténué vers les bords du canevas ; pictogramme gravé à fond
uniformisé.

```
metal-fx
Copyright (c) Jakub Antalik

This product includes software developed by Paper Design, Inc.

  Paper Shaders (https://github.com/paper-design/shaders)
  Copyright (c) Paper Design, Inc.
  Licensed under the Apache License, Version 2.0
  http://www.apache.org/licenses/LICENSE-2.0
```

Texte de la licence : [licenses/Apache-2.0.txt](licenses/Apache-2.0.txt).

```
MIT License

Copyright (c) 2026 Jakub Antalik

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## webgl-noise — bruit simplex 2D (MIT)

`snoise` (`src/fx/fx_common.hlsli`) suit l’algorithme de *webgl-noise* (Ian
McEwan, Ashima Arts ; Stefan Gustavson), comme `fxc_snoise` d’osai-ui.

```
Copyright (C) 2011 Ashima Arts. All rights reserved.
Copyright (C) 2011-2016 by Stefan Gustavson (Classic noise and others)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

## OKLab (Björn Ottosson, MIT)

Les matrices de conversion OKLab (`src/core/Color.cpp`) viennent de la
publication de Björn Ottosson (2020), « A perceptual color space for image
processing », dont le code de référence est sous licence MIT
(Copyright (c) 2020 Björn Ottosson).

## Police Ubuntu 0.83 (Ubuntu Font Licence 1.0)

L’aperçu est dessiné avec la police de l’interface d’OSAI (`Theme.qml` :
`fontFamily: "Ubuntu"`). LIGT embarque, sans aucune modification, trois
fichiers de la famille Ubuntu 0.83 : `Ubuntu-R.ttf`, `Ubuntu-M.ttf` et
`Ubuntu-B.ttf` (`resources/fonts/ubuntu/`, intégrés aux exécutables comme
ressources Qt). Ils proviennent du paquet `fonts-ubuntu` 0.83-6ubuntu1 de
l’archive Ubuntu (jammy), vérifié par la signature de l’archive et son
empreinte SHA-256. Ces polices restent sous Ubuntu Font Licence 1.0 et ne sont
pas couvertes par la licence de LIGT.

```
Copyright 2010, 2011 Canonical Ltd.
This Font Software is licensed under the Ubuntu Font Licence, Version 1.0.
https://launchpad.net/ubuntu-font-licence
```

Texte de la licence : [licenses/Ubuntu-Font-Licence-1.0.txt](licenses/Ubuntu-Font-Licence-1.0.txt)
(également dans `resources/fonts/ubuntu/LICENCE.txt`). Ubuntu et Canonical sont
des marques déposées de Canonical Ltd.

## Qt 6 (LGPL v3)

L’application et la ligne de commande utilisent Qt 6 (Core, Gui, Svg,
Concurrent, Widgets), liée dynamiquement, comme OSAI.

## Éléments originaux

Les 37 pictogrammes intégrés (`src/core/Glyphs.cpp`), les effets de verre, le
solveur de couleurs et la reproduction de l’écran d’OSAI sont écrits pour LIGT.
Aucune image ni icône de tiers n’est embarquée ; la seule police embarquée
est Ubuntu (ci-dessus). Les formules WCAG 2.x
(luminance relative, rapport de contraste) suivent la spécification du W3C.
