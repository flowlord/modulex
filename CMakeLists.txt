# LIGT — Logiciel Interne Générateur de Thèmes OSAI (ex-Modulex)
#
# Application Windows 10/11 x64. Le rendu des effets passe par Direct3D 11
# (shaders de calcul HLSL, toutes cartes graphiques, repli WARP). Le même code
# de shading est compilé en C++ pour le rendu de référence utilisé par les
# tests ; la construction hors Windows n'existe que pour le développement et
# la CI (option LIGT_DEV_ALLOW_NON_WINDOWS).
cmake_minimum_required(VERSION 3.21)

project(LIGT
    VERSION 2.1.0
    DESCRIPTION "Logiciel Interne Générateur de Thèmes OSAI (ex-Modulex)"
    LANGUAGES CXX)

option(LIGT_BUILD_APP "Construire l'application graphique ligt.exe" ON)
option(LIGT_BUILD_CLI "Construire l'outil en ligne de commande ligt-cli" ON)
option(LIGT_BUILD_TESTS "Construire les tests Qt Test" ON)
option(LIGT_DEV_ALLOW_NON_WINDOWS
    "Développement/CI uniquement : construire hors Windows avec le rendu CPU de référence" OFF)
option(LIGT_PRECOMPILE_SHADERS "Compiler les shaders HLSL avec fxc pendant la construction (Windows)" ON)
set(LIGT_OSAI_SRC "" CACHE PATH
    "Facultatif : dossier src/ d'un kit OSAI 22 pour le test d'acceptation par le vrai ThemeManager")

if(NOT WIN32 AND NOT LIGT_DEV_ALLOW_NON_WINDOWS)
    message(FATAL_ERROR
        "LIGT est une application Windows 10/11 x64 (Direct3D 11).\n"
        "Pour le développement ou la CI uniquement : -DLIGT_DEV_ALLOW_NON_WINDOWS=ON "
        "(rendu CPU de référence, aucune accélération GPU).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

include(cmake/LigtCompilerFlags.cmake)
include(cmake/LigtQt.cmake)

# Tous les exécutables dans <build>/bin : chemins identiques sous Windows et
# ailleurs (CI, script de paquet), quelle que soit la version de Qt.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Windows : Qt MSVC trouvé automatiquement sous C:/Qt si besoin (voir LigtQt.cmake).
ligt_find_qt()
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Svg Concurrent)
if(LIGT_BUILD_APP)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
endif()
if(LIGT_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()
endif()
qt_standard_project_setup()

add_subdirectory(src/fx)
add_subdirectory(src/core)
if(WIN32)
    add_subdirectory(src/gpu)
endif()
add_subdirectory(src/render)
if(LIGT_BUILD_CLI)
    add_subdirectory(src/cli)
endif()
if(LIGT_BUILD_APP)
    add_subdirectory(src/app)
endif()
if(LIGT_BUILD_TESTS)
    add_subdirectory(tests)
endif()
