# Icon effects

All icons are static (PNG): no effect is animated. An icon is made of a drop shadow, a rounded
**plate** (the material) and a **pictogram** (the style). The canvas is square (256, 512 or
1024 px; OSAI displays categories at 92 px and list icons at 40 px).

## Shapes

Squircle (superellipse with exponent 3 to 8, continuous corners), rounded square or circle,
defined by analytic signed distances. A quarter-circle bevel whose normal drives the lighting,
the glass and the highlights.

## Materials

| Material | Rendering |
|---|---|
| **Metal** | "Liquid metal" pattern of the **Metal** component of osai-ui (Effects Studio), faithfully transcribed: Chromatic, Silver, Gold presets (light and dark variants of the Studio) or the theme tint in "color burn" mode. Types: **Badge** (bright core under the pictogram and inner glow, Badge-type layers), **Button** (metal ring around a dark plate, metal pictogram, like the Circle button type) and **Solid** (pattern over the whole plate, engraved pictogram). Top edge light and a static glint at the brightest point of the border, like the halo of the component at rest. The frozen instant of the pattern is adjustable. |
| **Liquid glass** | Refraction of the background near the edges (bevel profile), magnification, chromatic dispersion, tint, specular highlights, light-facing edge and an opposite inner reflection, caustic. |
| **Frosted glass** | Heavily blurred background, milk (light) or smoked (dark) tone in a gradient, taken from the glass of OSAI's Files folders; grain, top highlight and one-pixel edge. |
| **Transparent glass** | Almost invisible body, denser edges, edge lights and specular highlight: OSAI's real background stays visible. |
| **Flat gradient** | Vertical gradient, sheen, edge light and bevel shading. |

### Background seen through the glass

A PNG icon cannot read the OSAI screen. For liquid and frosted glass, LIGT **captures** the
theme's background behind the icon's position in the XMB and merges it into the icon. In
**adaptive** mode (default), the capture is blended with the average of the row: category icons
move horizontally, so the glass stays accurate wherever they are. Small list icons, which scroll
vertically, use **real transparency** instead (adjustable).

## Pictograms

37 original drawings (24 × 24 grid), or an imported SVG or PNG file (a PNG without transparency is
read by its luminance). Styles: ink (with a soft shadow), engraved (tinted and uniform recess
background, lit walls), embossed, metal (like the "Text" type of the Metal component), and glass.
The automatic style chooses the ink, except for metal (which depends on the type). The automatic
ink is the **opposite** color of the plate.

## Classic filters

A family of classic filters, replacing the filters of the former Modulex (its code was not
available: the list may need adjusting). Applied after the effects, as a still image, to the icons,
the wallpaper or both, with a strength from 0 to 100 %:

| Filter | Rendering |
|---|---|
| Black & white | Luminance, slightly raised contrast. |
| Sepia | Classic sepia matrix. |
| Vintage | Faded colors, lifted blacks, warm highlights and cool shadows. |
| Duotone | Shadows and highlights in two chosen colors (indigo and peach by default, opposite each other). |
| Pastel | Lighter, less saturated. |
| Vivid | Boosted saturation and contrast. |
| Cool, Warm | Color temperature. |
| Posterize | 2 to 8 levels per channel, flat areas. |
| Pixel art | Block sampling (block size in % of the icon; a quarter of a % of the wallpaper height). |
| Negative | Inverted colors. |

The wallpaper filter is applied **before** the background analysis: the opposite colors, the
measured contrasts and the readability scrim are computed on the filtered background (so a
negative switches the theme to light). The scrim is applied after the filter and without blocks:
readability stays guaranteed. The drop shadow of the icons is not filtered. When the filter targets
the icons **and** the wallpaper, the captured glass reads the unfiltered background, which the icon
filter then transforms: the background seen through the glass is never filtered twice.

The same code (`fx_filter`, `fx_pixelate` in `src/fx/fx_common.hlsli`) runs on the GPU and in the
reference CPU renderer; Direct3D 11 / CPU parity is checked with and without filters.

## Random and reset

**🎲 Random** (Effects section, Ctrl+R; `--random-effects <seed>` on the command line) draws a
combination of shape, material, light, pictogram, shadow and filter within ranges chosen to stay
harmonious: light always from above, pictogram always readable (ink, engraved or embossed styles,
automatic opposite ink), filter in 40 % of the cases, on the icons only. Colors, wallpaper, export
and glass mode are kept. The draw depends only on the seed (same seed, same result on every machine).
**Undo** goes back to the previous effects; **Reset all** restores the section to its default values;
the **↺** button next to each setting resets that setting alone (it is greyed out until the setting
has changed).

## Generated wallpapers

Gradient (with a halo behind the XMB selection), aurora, enlarged liquid metal and glass bubbles,
in an adjustable hue (264°: OSAI blue). Image settings: brightness (in linear light), contrast,
saturation, hue, vignette, grain; systematic dithering against banding.
