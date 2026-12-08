# Opposite-color system

Goal: no OSAI text should blend into the background, whether on the wallpaper itself or on
the panels.

## Background analysis

The background is reduced to 960 × 540 and sampled (2 × 2 pixel cells, at most 2,048
points per zone) in the areas where OSAI draws: the XMB list, the selected entry, the row of
categories, the category name and the status bar. These zones are computed from the QML for
1280 × 720, 1920 × 1080 and 2560 × 1440. K-means clustering in OKLab gives the dominant colors
and the dominant hue.

## Proposal

1. **Polarity**: the text (light or dark) that achieves the best contrast on the entry area
   decides between a light and a dark theme. In a light theme, OSAI displays the wallpaper in
   *Fit* mode, so LIGT exports an exact 16:9 wallpaper.
2. **Hues**: the accent takes the **opposite** of the dominant hue of the background (or a split
   complementary, triadic, analogous or monochrome harmony); surfaces and texts take a light
   tint matching the background.
3. **Lightness**: each token starts from a value "opposite" to the background, then is moved
   towards the extreme by bisection, keeping hue and chroma, until it satisfies its rules.
   Values are rounded to 8 bits before being checked.
4. **Readability scrim**: if the most extreme text is not enough (busy background), a soft band
   is darkened (or lightened) under the XMB and the status bar, by the minimum amount needed.
   The same calculation (`scrim_weight`) is used by the GPU and by the analysis.
5. **Selection plate**: a subtle light veil when possible, otherwise a protective dark glass;
   never a plate that OSAI would render translucent (`readablePlate`).
6. **Pinned colors**: kept as they are. With "Guarantee readability", only their lightness is
   corrected, by the minimum amount, and the correction is reported.

## Contrast rules

Measured at the 2nd percentile of the background points (isolated points do not block a rule),
with the real opacity of the text. Levels: AA (4.5:1 for text, 3:1 for graphics) or AAA (7:1).

| Rule | Foreground | Background |
|---|---|---|
| XMB entries | textPrimary at 72 % | wallpaper (list) |
| Selected entry | textPrimary | plate over the background |
| Description | textSecondary at 84 % | plate over the background |
| Category name | textPrimary | wallpaper |
| Clock | textPrimary | status bar gradient |
| Date, indicators | textDim | status bar gradient |
| Active network, low battery | accent, danger (3:1) | status bar |
| Animated Agent icon | accent (3:1) | category row |
| Titles, messages, labels | textPrimary / textSecondary / textDim | surface |
| Gallery cards | textPrimary / textSecondary / textDim | surfaceAlt, plate |
| Selected button, confirmation | textPrimary, accent | plate over surface |
| Volume, active borders | accent (3:1) | surface |
| Application bar numbers | accentText | accent |
| Urgent notification | danger | surface |
| Close cross on hover | accentText (3:1) | danger |
| Start-up | textPrimary | backgroundBase |
| Hairlines, visible selection | hairline, plate (decorative) | surface |

Icon pictograms also receive an opposite ink: the color with the highest contrast against the
plate (at least 3:1, WCAG 1.4.11), then measured on the rendered icon. The **readability map** in
the preview colors each area of the background according to the contrast of the main text.
