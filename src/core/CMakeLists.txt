# Cœur de LIGT : couleurs, contraste, icônes, aperçu, paquets .them (Qt Core/Gui).
add_library(ligt_core STATIC
    Color.cpp Color.h
    OsaiFormat.h
    Xmb.cpp Xmb.h
    WallpaperAnalysis.cpp WallpaperAnalysis.h
    Palette.cpp Palette.h
    PaletteSolver.cpp PaletteSolver.h
    IconSlots.cpp IconSlots.h
    Glyphs.cpp Glyphs.h
    Filters.cpp Filters.h
    Randomizer.cpp Randomizer.h
    Params.cpp Params.h
    Recipe.cpp Recipe.h
    Renderer.h
    CpuKernels.h
    CpuRenderer.cpp
    IconFactory.cpp IconFactory.h
    WallpaperFactory.cpp WallpaperFactory.h
    PreviewComposer.cpp PreviewComposer.h
    Zip.cpp Zip.h
    ThemeValidator.cpp ThemeValidator.h
    ThemeEngine.cpp ThemeEngine.h
    ThemePackage.cpp ThemePackage.h
)
target_include_directories(ligt_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ligt_core PUBLIC ligt_fx Qt6::Core Qt6::Gui Qt6::Svg Qt6::Concurrent PRIVATE ligt_flags)

# Police de l'interface OSAI pour l'aperçu (Ubuntu 0.83, Ubuntu Font Licence 1.0 :
# resources/fonts/ubuntu/LICENCE.txt). Fichiers d'origine, intégrés tels quels.
qt_add_resources(ligt_core ligt_fonts
    PREFIX /ligt/fonts
    BASE ${PROJECT_SOURCE_DIR}/resources/fonts/ubuntu
    FILES
        ${PROJECT_SOURCE_DIR}/resources/fonts/ubuntu/Ubuntu-R.ttf
        ${PROJECT_SOURCE_DIR}/resources/fonts/ubuntu/Ubuntu-M.ttf
        ${PROJECT_SOURCE_DIR}/resources/fonts/ubuntu/Ubuntu-B.ttf
)
