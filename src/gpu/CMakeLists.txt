# Moteur Direct3D 11 (Windows uniquement).
set(LIGT_SHADER_FILES
    fx_params.h fx_common.hlsli fx_icon.hlsli fx_wall.hlsli
    hlsl/fx_hlsl.h hlsl/cs_icon.hlsl hlsl/cs_wall.hlsl hlsl/cs_blur.hlsl)
set(FX_DIR ${CMAKE_SOURCE_DIR}/src/fx)
set(GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${GEN_DIR})
list(TRANSFORM LIGT_SHADER_FILES PREPEND "${FX_DIR}/" OUTPUT_VARIABLE LIGT_SHADER_DEPENDS)
# Liste transmise avec « | » : un « ; » serait découpé par la ligne de commande.
string(REPLACE ";" "|" LIGT_SHADER_FILES_ARG "${LIGT_SHADER_FILES}")

# Sources HLSL embarquées : compilation à l'exécution (d3dcompiler_47) si fxc manque.
add_custom_command(
    OUTPUT ${GEN_DIR}/ligt_shader_sources.h ${GEN_DIR}/ligt_shader_sources.cpp
    COMMAND ${CMAKE_COMMAND} -DOUT=${GEN_DIR}/ligt_shader_sources -DBASE=${FX_DIR}
            "-DFILES=${LIGT_SHADER_FILES_ARG}" -P ${CMAKE_SOURCE_DIR}/cmake/EmbedFiles.cmake
    DEPENDS ${LIGT_SHADER_DEPENDS} ${CMAKE_SOURCE_DIR}/cmake/EmbedFiles.cmake
    COMMENT "Embarquement des sources HLSL"
    VERBATIM)

add_library(ligt_gpu STATIC
    D3D11Engine.cpp D3D11Engine.h
    D3D11Renderer.cpp D3D11Renderer.h
    ${GEN_DIR}/ligt_shader_sources.cpp ${GEN_DIR}/ligt_shader_sources.h)
target_include_directories(ligt_gpu PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${GEN_DIR})
target_link_libraries(ligt_gpu PUBLIC ligt_core PRIVATE ligt_flags d3d11 dxgi)

# Précompilation par fxc (Windows SDK) : aucun coût de compilation au démarrage.
if(LIGT_PRECOMPILE_SHADERS)
    find_program(LIGT_FXC fxc
        HINTS "$ENV{WindowsSdkVerBinPath}/x64" "$ENV{WindowsSdkBinPath}/x64"
              "${CMAKE_WINDOWS_KITS_10_DIR}/bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/x64")
    if(LIGT_FXC)
        foreach(entry IN ITEMS "cs_icon:CSIcon" "cs_blur:CSBlur" "cs_wall:CSWall")
            string(REPLACE ":" ";" pair "${entry}")
            list(GET pair 0 name)
            list(GET pair 1 fn)
            add_custom_command(
                OUTPUT ${GEN_DIR}/${name}.h
                COMMAND ${LIGT_FXC} /nologo /T cs_5_0 /E ${fn} /O3 /Vn g_${name} /Fh ${GEN_DIR}/${name}.h
                        ${FX_DIR}/hlsl/${name}.hlsl
                DEPENDS ${LIGT_SHADER_DEPENDS}
                COMMENT "fxc ${name}.hlsl (${fn})"
                VERBATIM)
            target_sources(ligt_gpu PRIVATE ${GEN_DIR}/${name}.h)
        endforeach()
        target_compile_definitions(ligt_gpu PRIVATE LIGT_HAVE_PRECOMPILED_SHADERS)
        message(STATUS "LIGT : shaders HLSL précompilés par ${LIGT_FXC}")
    else()
        message(STATUS "LIGT : fxc introuvable, shaders compilés au premier lancement (cache disque)")
    endif()
endif()
