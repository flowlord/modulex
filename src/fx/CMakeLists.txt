# Sources des effets : dialecte commun HLSL / C++ (voir docs/ARCHITECTURE.md).
add_library(ligt_fx INTERFACE)
target_include_directories(ligt_fx INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

set(LIGT_FX_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/fx_params.h
    ${CMAKE_CURRENT_SOURCE_DIR}/fx_common.hlsli
    ${CMAKE_CURRENT_SOURCE_DIR}/fx_icon.hlsli
    ${CMAKE_CURRENT_SOURCE_DIR}/fx_wall.hlsli
    ${CMAKE_CURRENT_SOURCE_DIR}/hlsl/fx_hlsl.h
    ${CMAKE_CURRENT_SOURCE_DIR}/hlsl/cs_icon.hlsl
    ${CMAKE_CURRENT_SOURCE_DIR}/hlsl/cs_wall.hlsl
    ${CMAKE_CURRENT_SOURCE_DIR}/hlsl/cs_blur.hlsl
    CACHE INTERNAL "Sources HLSL de LIGT")
