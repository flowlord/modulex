# LIGT 2 architecture

## Render pipeline

```
Project (Recipe: settings, pinned colors, files)
  │
  ├─ 960 × 540 working wallpaper (filter included, no scrim) ──► Analysis (OSAI list zones, OKLab)
  │                                               │
  │                                               ▼
  │                                  Opposite-color solver
  │                                  (12 tokens, 25 rules, scrim)
  │                                               │
  ├─ Final wallpaper (scrim included, 16:9) ◄─────┤
  ├─ Icons: plan (shape, material, contrasting ink, captured background) ──► batched rendering
  └─ Preview: QPainter composition at the exact OSAI QML positions
                                                  │
Export: wallpaper JPEG/PNG + preview + icon PNGs + theme.json (+ ligt/) ─► strict ZIP
         ─► OSAI 22 validation (ThemeManager rules) ─► atomic write
```

`ThemeEngine` caches each step according to its own inputs only: changing a shadow
re-runs neither the wallpaper analysis nor the palette, and an unchanged icon is not
recomputed. `RenderService` runs everything in a low-priority thread, merges requests
(only the latest one is rendered) and abandons an outdated request between two steps.

## Shared HLSL / C++ dialect

The effects (`src/fx/*.hlsli`) are written once, in a subset common to HLSL (compute
shaders `cs_5_0`) and C++20:

- `float2/3/4` types and HLSL intrinsics (`lerp`, `saturate`, `smoothstep`, `frac`…)
  provided on the C++ side by `fx_cpp.h`;
- only `.x .y .z .w` components (no swizzling); `rgb(v)`, `f3(s)`…;
- `FXFN`, `FX_CONST` and `FX_UNROLL` keywords defined differently for each language;
- shared parameters (`fx_params.h`) made only of `float4`, so the HLSL constant buffer
  layout is identical to the C++ structure;
- integer hashing and simplex noise with exact arithmetic: the same patterns on every
  graphics card and on the CPU (no `frac(sin(x))`).

On the HLSL side, `cs_icon.hlsl` declares the constant buffer `U`, the textures and the
samplers, then includes `fx_icon.hlsli`. On the C++ side, `CpuKernels.h` includes the
**same file** inside a structure: the functions become methods that see `U` and the
samplers as HLSL globals.

Checks: `glslangValidator` compiles the three shaders (`hlsl_*` tests), `fxc` compiles
them during the Windows build, and `tst_d3d11_parity` compares Direct3D 11 (WARP in CI)
and the C++ output pixel by pixel.

## Direct3D 11 engine (`src/gpu`)

- Adapter: `IDXGIFactory6::EnumAdapterByGpuPreference` (high performance or power saving),
  otherwise the first hardware adapter, otherwise WARP. The executable also exports
  `NvOptimusEnablement` and `AmdPowerXpressRequestHighPerformance`.
- Shaders: precompiled by `fxc` (generated headers), or compiled once by
  `d3dcompiler_47.dll` from the embedded sources, then cached on disk.
- Icons: per job, a separable blur of the mask (2 `CSBlur` passes), then `CSIcon`. All icons
  of a batch are submitted before the first read-back (a single GPU wait). Textures are
  reused from one render to the next.
- Wallpapers: source texture in `R8G8B8A8_UNORM_SRGB` with a mip chain (`GenerateMips`), so
  reducing an 8K photo to 1080p is filtered in linear light; `CSWall` applies the settings,
  generators and scrim.
- Output is written directly as premultiplied BGRA (`QImage::Format_ARGB32_Premultiplied`):
  no CPU conversion after read-back.
- Device loss: automatic switch to the CPU, without interrupting the application.

## Fidelity to OSAI 22

`OsaiFormat.h` and `Xmb.h` reuse the constants of the OSAI kit: `ThemeManager.cpp` (limits,
identifier, versions, icons, `SMn` mapping), `XmbBar.qml` (`catSelX = 0.27 W`,
`baseY = 0.395 H`, 132–166 px spacing, selected row at `baseY + max(138, 0.205 H)`, 58 px
step, row fading), `XmbCategory.qml` (92 px icon, inactive 57 px at 48 %), `XmbItem.qml`
(47 px plate, radius 8, texts 22/17/13 px), `LegacyBackground.qml` (Fit in light themes,
Crop in dark themes), `Theme.qml` (`light` = luminance of `surface` > 0.5; plate drawn
translucent if too close to the text; `Ubuntu` font) and `StatusBar.qml`.

The Ubuntu 0.83 font (Regular, Medium, Bold) is embedded as a Qt resource
(`resources/fonts/ubuntu/`) and registered at start-up (`installPreviewFonts()`), so the
preview does not depend on the fonts installed on the machine. The `DemiBold` used by
OSAI's QML is served by the Medium file, without synthetic bold.

Because the formulas are OSAI's own, the preview reproduces its quirks too: the second
line above the selection (faded to about 23 % when greyed out) moves under the category
name, exactly as in the XMB.

Since OSAI 22.0.0, only the submenus listed in the `iconsByAction` table of `Main.qml` are
displayed. `OsaiFormat.h` holds that list (`usedSubmenus`, `readIconKeys`); LIGT exports
nothing else and reports legacy names.

`ThemeValidator` transcribes `zipFiles()` and `inspectPackage()` rule by rule.
`tst_osai_acceptance` installs the generated themes into the original `ThemeManager`.
