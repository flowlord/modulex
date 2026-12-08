# LIGT 2.1.0 — OSAI 22.0.0, filters, Random

Target: **OSAI 22.0.0** (OSAI 22 source code: `ThemeManager.cpp`, `Main.qml`),
`.them` format 2, `shell_major` 22, target `osai`.

- **OSAI 22.0.0 compliance**: `shell_major` 22 and target `osai` (the application name since
  OSAI 22); "compatible with OSAI 21 and 22" option (`shell_major` 21, target `osai-desktop`).
  Validation transcribed from the new `ThemeManager`: format 2 from `shell_major` 15 to 22, future
  version refused, targets `osai`, `osai-shell` and `osai-desktop`.
- **No legacy file names**: only the 21 `SMn` submenus actually displayed by OSAI 22 (`iconsByAction`
  table of `Main.qml`) are exported. `SM1`, `SM11`, `SM14`, `SM17`, `SM26`, `SM27`, `SM28` (never read
  any more) and the color alias `onAccent` (OSAI reads `accentText`) are no longer exported. The
  validator reports legacy names; an old imported theme is cleaned up.
- **Classic filters**, applied to the icons, the wallpaper or both: black & white, sepia, vintage,
  duotone, pastel, vivid, cool, warm, posterize, pixel art, negative, with strength. Same code on the
  GPU and the CPU; opposite colors and readability scrim are computed after the wallpaper filter.
- **🎲 Random** (Effects section, Ctrl+R; `--random-effects <seed>`): harmonious, always-readable,
  reproducible combinations; **Undo** and **Reset all**.
- **↺ button next to each setting**: back to the default value.
- **Windows**: the MSVC build of Qt is found automatically under `C:\Qt` (no more need for
  `CMAKE_PREFIX_PATH`); clear message when only the MinGW build of Qt is installed; Qt libraries are
  copied next to `LIGT.exe` and `ligt-cli.exe` after each build (no more "Qt6Widgets.dll not found"
  error); tests run with the Qt DLLs without changing `PATH`.
- Acceptance test against the `ThemeManager` of OSAI 22.0.0 (version read from the supplied source
  code); Direct3D 11 / CPU parity extended to filters.

# LIGT 2.0.0 — complete redesign (formerly Modulex)

Target: **OSAI 22** (OSAI-22 branch, desktop 21.0.0), `.them` format 2, `shell_major` 21.

- New Windows 10/11 x64 application (Qt 6 Widgets) and `ligt-cli`.
- Effects rendered on the graphics card: HLSL compute shaders, Direct3D 11, "high performance"
  adapter, WARP then CPU fallback; shaders precompiled by `fxc` or cached on disk; reused textures;
  one GPU round trip per icon batch.
- Common HLSL/C++ dialect: the same effect code runs on the GPU and in the reference CPU renderer
  used by the tests.
- Automatic opposite-color system: background analysis where OSAI draws, polarity, accent opposite
  the dominant hue (or harmony), 25 contrast rules faithful to OSAI's QML, readability scrim,
  pinned colors corrected to the minimum, AA/AAA levels.
- Effects from the Effects Studio without animation: metal (Metal component of osai-ui, Badge, Button
  and Solid types, Chromatic, Silver, Gold and theme tint), liquid glass, frosted glass (milk or
  smoked), transparent glass, flat.
- Icons with rounded shapes (squircle, rounded square, circle), 37 original pictograms, SVG/PNG import,
  automatic opposite ink (≥ 3:1), shadows and bevel.
- All icons read by OSAI 22: 10 required categories, eXplorer, Static agent (disabled by default to
  keep the native animated icon), 9 interface icons, submenus SM1–SM28 without SM11, optional logo.
- Faithful preview generator: XMB (Settings, Power, User), dialog, notifications, theme gallery, icon
  sheet, readability map; gallery thumbnail embedded in the package. Text drawn with OSAI's font
  (Ubuntu 0.83, Ubuntu Font Licence 1.0), embedded in LIGT.
- Wallpapers: import (16:9 crop, focal point, zoom) or generation (gradient, aurora, liquid metal,
  glass bubbles); image settings.
- Reproducible packages (same project → same SHA-256), strict ZIP, validation against the exact rules
  of OSAI's `ThemeManager` before an atomic write.
- Embedded project (`ligt/recipe.json`) to reopen a theme; import of existing themes.
- Tests: colors and solver, ZIP/Deflate, validation (including the malicious archives from OSAI's
  test), material rendering, export/import, HLSL shaders, Direct3D 11/CPU parity (Windows), acceptance
  by OSAI's `ThemeManager`.
