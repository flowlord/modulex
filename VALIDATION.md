# Validation of LIGT 2.1.0 (22 November 2026)

Against the **OSAI 22.0.0 source code** supplied (`osai-main`): `ThemeManager.cpp` and `Main.qml`
read line by line and compared with the previous kit (OSAI-22 at 21.0.0). Changes affecting themes:
`shell_major` 22 and target `osai` accepted (format 2 from 15 to 22, future version refused),
`SM21` shares the built-in image of `SM14`, the built-in `system` icon replaced by the fallback
image. The XMB QML (`XmbBar`, `XmbItem`, `Theme`) only changed in its comments: the preview remains
exact. Only 21 `SMn` submenus are still requested by the interface (`iconsByAction`).

Environment: Ubuntu 24.04, GCC 13.3, Qt 6.4.2, reference CPU rendering.

- **`tst_osai_acceptance` with the OSAI 22.0.0 `ThemeManager`** (compiled as is, `OSAI_VERSION` read
  from its `CMakeLists.txt`): 8 cases passed. Five LIGT themes (`shell_major` 22, target `osai`) are
  installed, activated, expose exactly the 12 colors, and serve their **42 icons** from the package;
  a theme in "compatible with OSAI 21 and 22" mode installs in V21.
- `tst_package`: 37 cases passed, including: versions 15 to 22 accepted and 23 refused; targets
  `osai`, `osai-shell`, `osai-desktop` accepted, any other target refused; legacy names reported;
  export without any legacy name (every file in `icons/` is read by OSAI 22, 21 `SMn`, no `onAccent`);
  old imported theme cleaned up (`SM1`, `SM14` not kept); 21-compatible manifest; **classic filters**
  (each filter changes the icon without touching its silhouette, neutral black & white, pixel art by
  blocks, wallpaper filtered alone, unfiltered wallpaper behind the glass when the filter also targets
  the icons).
- `tst_core`: 18 cases passed, including **random draws** (reproducible, within bounds, 5 materials and
  at least 6 filters over 300 draws, ≈ 60 % without filter, light from above, readable pictogram styles,
  colors, wallpaper and export preserved) and **reset** (per group, per setting, value equal to the
  default).
- Modified HLSL shaders (filters): `hlsl_cs_icon`, `hlsl_cs_wall`, `hlsl_cs_blur` compile (glslang);
  Direct3D 11 engine and parity test (extended to 5 filtered icons and 2 filtered wallpapers) compiled
  for Windows x64 by mingw-w64 with `-Werror`.
- The 5 projects in `presets/` produce conforming themes (0 warnings), `shell_major` 22, target `osai`,
  21 `SMn`, 12 colors, no legacy name. An old theme from the `osai-them` repository (`astro_calypso`,
  V20) is accepted for compatibility, and its `SM1`, `SM17`, `SM26`–`SM28` files are reported.
- **AddressSanitizer + UndefinedBehaviorSanitizer**: `tst_core`, `tst_package` and the application
  smoke test (tabs, ↺ buttons, Random bar) without any error.
- Visual check: the 11 filters on a liquid-glass theme (wallpaper and icons), pixel art and duotone on
  metal icons, six random draws.
- CMake module `LigtQt.cmake` verified in script mode (kit found by `QTDIR`, natural sorting of versions
  6.12 > 6.9 > 6.8, MinGW/missing error message); the `windeployqt` deployment after the build is verified
  by the Windows CI.

### Windows (GitHub Actions, windows-2022, MSVC, Qt 6.8.3)

Run no. 7 (`357e372`): https://github.com/flowlord/modulex/actions/runs/45045993465

- CMake configuration with `LigtQt.cmake`, MSVC build, `tst_core`, `tst_package` and
  `tst_d3d11_parity_warp`: passed.
- **Direct3D 11 (WARP) / CPU parity with filters**: 10 icons (5 materials, duotone, posterize, pixel art,
  negative, vintage) and 3 wallpapers (no filter, sepia, pixel art), maximum difference 1/255.
- Example theme `metal-studio`: `shell_major` 22, target `osai`, **45 files** (51 before: the old `SMn`
  files are gone), conforming, 0 warnings.
- Standalone `LIGT-2.1.0-windows-x64.zip` package (37.1 MB): passed.

Run no. 8 (`80c56e9`): https://github.com/flowlord/modulex/actions/runs/45046776264

- **0 MSVC warnings** (shadowed names fixed).
- **`LIGT.exe` launched from `build/windows-release/bin` without Qt in the `PATH`**: DLLs and plugins
  copied by `windeployqt` after the build are present, smoke test passed — the double-click case.
- Uploading the artifacts remains blocked by the GitHub account's storage quota (no effect on the build).

Not verified: Qt 6.12 (the CI uses Qt 6.8.3 LTS), a real graphics card, display in a real OSAI session.

# Validation of LIGT 2.0.0 (20 November 2026)

## Executed

Environment: Ubuntu 24.04, GCC 13.3, Qt 6.4.2, development build outside Windows
(`LIGT_DEV_ALLOW_NON_WINDOWS`, reference CPU rendering), 4 cores.

- Full build (core, CLI, application, tests) in Debug and Release: no warning with
  `-Wall -Wextra -Wpedantic`.
- `tst_core`: 17 cases passed — OSAI font embedded (Ubuntu registered, Regular / Medium / Bold faces
  verified, increasing advances), sRGB, OKLab and gamut, WCAG contrast (#777 on white = 4.48:1), Qt
  `#AARRGGBB` format, `readablePlate` rule of Theme.qml, solver on dark, light, striped (automatic scrim
  required) and colored backgrounds (opposite accent at more than 150°), AAA level, pinned colors
  corrected or kept, settings and JSON projects, identifier rules.
- `tst_package`: 29 cases passed — Deflate (dynamic, fixed, stored and mixed zlib vectors; refusal of an
  exceeded size), CRC-32, `ZipWriter` refuses what OSAI refuses, minimal archive and "Compress" archive
  accepted, `shell_major` 15/19/21 accepted and 22 refused, mandatory `system` icon, the 7 malicious
  archives of OSAI's test (traversal, link, duplicate manifest, announced size, wildcard, absolute path,
  backslash), plus reserved identifier and misplaced manifest refused, five materials rendered
  (determinism, transparent corners, ink ≥ 3:1), four wallpaper generators, complete export validated and
  **reproducible** (same SHA-256), re-import of the embedded project, import of any theme.
- `tst_osai_acceptance`: 7 cases passed — the **real** `ThemeManager.cpp` and `CommandRunner.cpp` of the
  supplied OSAI-22 kit are compiled as they are; five LIGT themes (liquid glass, metal, light frosted,
  transparent, light flat) are installed, activated, expose exactly the 12 colors produced, serve the
  47 icons from the package, the wallpaper and the gallery preview.
- `hlsl_cs_icon`, `hlsl_cs_wall`, `hlsl_cs_blur`: the shaders compile with the glslang 15.1 HLSL front end.
- The 5 projects in `presets/` produce conforming themes (0 warnings), 2.6 to 5.2 MB; `unzip -t` and
  Python's `zipfile` read the archives without error.
- Direct3D 11 engine (`D3D11Engine.cpp`) and GPU/CPU parity test compiled for Windows x64 by mingw-w64
  (GCC 13, `-Wall -Wextra -Werror`).
- Application: off-screen smoke test (`--smoke-test`) passed, with and without an open project; preview
  rendered, palette, contrasts and icons displayed.
- **AddressSanitizer + UndefinedBehaviorSanitizer**: `tst_core`, `tst_package` and `tst_osai_acceptance`
  pass without any error (shading compiled as C++, Deflate, ZIP, complete export, OSAI acceptance);
  building a full theme (`metal-bouton-or`, 47 icons at 512/256 px) and the application smoke test,
  instrumented: no error.
- Re-import of an exported theme: identity and settings identical to the project.
- Reference CPU rendering (3 threads, this container): a complete theme (1920 × 1080 wallpaper, 47 icons
  at 512/256 px, preview, validation) in about 14 s.

## Windows (GitHub Actions, windows-2022)

Run no. 1 (`c43275f`): https://github.com/flowlord/modulex/actions/runs/44704775108

- CMake configuration and **full build with MSVC 19.44 (VS 2022) and Qt 6.8.3**: passed (application,
  CLI, Direct3D 11 engine, tests).
- `tst_core` and `tst_package`: passed on Windows.
- **`tst_d3d11_parity_warp`: passed.** The Direct3D 11 engine runs (WARP): separable blur, icons of the
  five materials and the "aurora" wallpaper are identical to the reference C++ within 3/255 (at most 0.1 %
  of values outside tolerance).
- The application smoke test had failed because of the path of the executable in the PowerShell script:
  all executables are now written to `<build>/bin`, whatever the Qt version.

Run no. 3 (`fc8b385`): https://github.com/flowlord/modulex/actions/runs/44706463283

- MSVC build, `ctest` (including `tst_d3d11_parity_warp`) and details of the Direct3D 11 (WARP) parity:
  passed.
- **Application smoke test (WARP): passed**; captures of the window and the tabs produced.
- **Example theme built on Windows** by `ligt-cli` with Direct3D 11 (WARP, shaders precompiled by `fxc`):
  `metal-studio.them`, 51 files, 5,165,344 bytes, built in 5.46 s, **OSAI 22 conforming, 0 warnings**,
  re-validated by `ligt-cli validate`.
- `windeployqt` package (LIGT.exe and ligt-cli.exe) and `.zip` archive + `.sha256` produced.
- Only the upload of the artifacts failed: the GitHub account's artifact storage quota was reached
  (independent of the code). Uploading no longer invalidates the build; artifacts are kept for 7 days.
- Finding: with `QT_QPA_PLATFORM=offscreen`, Qt on Windows looks for fonts in `<Qt>/lib/fonts` (empty)
  and the preview had no font. The OSAI font is now embedded (see below) and the CI launches the
  application and `ligt-cli` on the native Windows platform.

Run no. 4 (`3613375`): https://github.com/flowlord/modulex/actions/runs/44735091935

- All steps pass: build, tests, Direct3D 11 parity, **application launched on the native Windows platform**
  (smoke test), example theme conforming, built in 3.83 s (WARP).
- Slimmed package (no DXC compiler, no Qt6Network and its network, TLS and touch plugins): 30 files,
  52.9 MB, archive of 37.0 MB.
- **Standalone package**: the `ligt-cli.exe` of the package, with the CI's Qt removed from the `PATH`,
  builds a conforming theme (`givre-clair`).
- Artifact quota still reached: the upload fails without invalidating the build.
- Finding under DirectWrite: `Regular / Bold / Bold`. Ubuntu-M.ttf carries the legacy names "Ubuntu Light /
  Bold" (GDI style linking) in addition to the typographic names "Ubuntu / Medium"; DirectWrite files the
  face under "Bold", where it is confused with Ubuntu-B.ttf, and OSAI's DemiBold was drawn as Bold.
  Fixed: each weight is now served by a font configuration **verified against the file** (glyph advances
  compared with those read directly from the file by `QRawFont`), without synthetic bold; if Medium is not
  available, DemiBold falls back cleanly to Bold.

Run no. 5 (`ade45c0`): https://github.com/flowlord/modulex/actions/runs/44736822815

- All steps pass.
- **Under DirectWrite (native Windows platform), `ligt-cli info`: `Regular / Medium / Bold`**: OSAI's
  DemiBold is served by Ubuntu-M, verified on the file; same result for the `ligt-cli.exe` of the
  standalone package. `tst_core` (FreeType, off-screen) checks the same faces.
- Example theme conforming, built in 4.66 s (WARP).

## Prepared but not executed here

- Execution on a **real graphics card** (only WARP, Windows' software rasterizer, runs on the runners)
  and GPU performance measurements.
- Wine does not start in the development container: the Direct3D 11 path is only compiled there
  (mingw-w64).
- Installation on a real OSAI machine and display in an OSAI session (acceptance was verified through the
  `ThemeManager` code, not on screen).
- Font: Ubuntu 0.83 (original files of the `fonts-ubuntu` 0.83-6ubuntu1 package, Ubuntu archive signature
  and SHA-256 verified) is embedded; its faces are verified under fontconfig, FreeType and DirectWrite.
  A preview has not been compared visually with a capture of a real OSAI session (the version of the
  Ubuntu font installed there is not known).
