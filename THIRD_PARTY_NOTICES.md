# Third-party notices

LIGT is written for OSAI. The following elements derive from, or accompany, it.

## Paper Shaders — `liquidMetal` (Apache License 2.0), via `metal-fx` (MIT) and osai-ui

LIGT's liquid-metal pattern (`src/fx/fx_common.hlsli`: `metal_field`, `metal_channel`, `metal_color`)
and the metal composition of the icons (`src/fx/fx_icon.hlsli`: edge light, glint, Badge-type layers)
are transcribed from the **Metal** component of osai-ui (OSAI 22, `src/osai-ui/shaders/metal/metal.fx`
and `src/components/metal.c`), itself ported from the MIT package `metal-fx` (Jakub Antalik), which
embeds the `liquidMetal` shader from Paper Design.

Modifications: rewritten in LIGT's common HLSL/C++ dialect; still image (constant time, no animation);
applied to an icon plate (solid, Badge and ring types); static glint placed at the brightest point of the
edge and attenuated towards the edges of the canvas; engraved pictogram with a uniform background.

```
metal-fx
Copyright (c) Jakub Antalik

This product includes software developed by Paper Design, Inc.

  Paper Shaders (https://github.com/paper-design/shaders)
  Copyright (c) Paper Design, Inc.
  Licensed under the Apache License, Version 2.0
  http://www.apache.org/licenses/LICENSE-2.0
```

Licence text: [licenses/Apache-2.0.txt](licenses/Apache-2.0.txt).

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

## webgl-noise — 2D simplex noise (MIT)

`snoise` (`src/fx/fx_common.hlsli`) follows the algorithm of *webgl-noise* (Ian McEwan, Ashima Arts;
Stefan Gustavson), like `fxc_snoise` in osai-ui.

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

The OKLab conversion matrices (`src/core/Color.cpp`) come from Björn Ottosson's publication (2020),
"A perceptual color space for image processing", whose reference code is under the MIT licence
(Copyright (c) 2020 Björn Ottosson).

## Ubuntu 0.83 font (Ubuntu Font Licence 1.0)

The preview is drawn with OSAI's interface font (`Theme.qml`: `fontFamily: "Ubuntu"`). LIGT embeds,
without any modification, three files of the Ubuntu 0.83 family: `Ubuntu-R.ttf`, `Ubuntu-M.ttf` and
`Ubuntu-B.ttf` (`resources/fonts/ubuntu/`, built into the executables as Qt resources). They come from
the `fonts-ubuntu` 0.83-6ubuntu1 package of the Ubuntu archive (jammy), verified by the archive signature
and its SHA-256 fingerprint. These fonts remain under the Ubuntu Font Licence 1.0 and are not covered by
LIGT's licence.

```
Copyright 2010, 2011 Canonical Ltd.
This Font Software is licensed under the Ubuntu Font Licence, Version 1.0.
https://launchpad.net/ubuntu-font-licence
```

Licence text: [licenses/Ubuntu-Font-Licence-1.0.txt](licenses/Ubuntu-Font-Licence-1.0.txt)
(also in `resources/fonts/ubuntu/LICENCE.txt`). Ubuntu and Canonical are registered trademarks of
Canonical Ltd.

## Qt 6 (LGPL v3)

The application and the command-line tool use Qt 6 (Core, Gui, Svg, Concurrent, Widgets), dynamically
linked, as OSAI does.

## Original elements

The 37 built-in pictograms (`src/core/Glyphs.cpp`), the glass effects, the color solver and the
reproduction of the OSAI screen are written for LIGT. No third-party image or icon is embedded; the only
embedded font is Ubuntu (above). The WCAG 2.x formulas (relative luminance, contrast ratio) follow the
W3C specification.
