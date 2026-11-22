# Tests LIGT (Qt Test). Rendu CPU de référence : aucune carte graphique requise.
function(ligt_add_test name)
    qt_add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE ligt_core ligt_flags Qt6::Test)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 600)
    # Windows : DLL de Qt (dont Qt6Test) trouvées sans modifier le PATH du poste.
    if(WIN32 AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.22)
        ligt_qt_bin_dir(qt_bin)
        file(TO_NATIVE_PATH "${qt_bin}" qt_bin)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${qt_bin}")
    endif()
endfunction()

ligt_add_test(tst_core tst_core.cpp)
ligt_add_test(tst_package tst_package.cpp inflate_vectors.h)

# Les shaders HLSL compilent (glslang, frontal HLSL) — ignoré si absent.
find_program(LIGT_GLSLANG glslangValidator)
if(LIGT_GLSLANG)
    foreach(entry IN ITEMS "cs_icon:CSIcon" "cs_wall:CSWall" "cs_blur:CSBlur")
        string(REPLACE ":" ";" pair "${entry}")
        list(GET pair 0 name)
        list(GET pair 1 fn)
        add_test(NAME hlsl_${name}
                 COMMAND ${LIGT_GLSLANG} -D -V -S comp -e ${fn} -o ${CMAKE_CURRENT_BINARY_DIR}/${name}.spv
                         ${CMAKE_SOURCE_DIR}/src/fx/hlsl/${name}.hlsl)
    endforeach()
endif()

# Windows : parité Direct3D 11 (GPU ou WARP) / C++ de référence, sans Qt.
if(WIN32)
    add_executable(tst_d3d11_parity gpu/d3d11_parity.cpp)
    target_link_libraries(tst_d3d11_parity PRIVATE ligt_gpu ligt_fx ligt_flags)
    add_test(NAME tst_d3d11_parity_warp COMMAND tst_d3d11_parity --warp)
endif()

# Acceptation par le vrai ThemeManager d'OSAI 22 (kit fourni via LIGT_OSAI_SRC).
if(LIGT_OSAI_SRC)
    if(NOT EXISTS "${LIGT_OSAI_SRC}/src/backend/ThemeManager.cpp")
        message(FATAL_ERROR "LIGT_OSAI_SRC doit désigner le dossier src/ d'un kit OSAI 22")
    endif()
    ligt_add_test(tst_osai_acceptance tst_osai_acceptance.cpp
        ${LIGT_OSAI_SRC}/src/backend/ThemeManager.cpp
        ${LIGT_OSAI_SRC}/src/backend/CommandRunner.cpp)
    target_include_directories(tst_osai_acceptance PRIVATE ${LIGT_OSAI_SRC}/src ${LIGT_OSAI_SRC}/src/backend)
    # Version d'OSAI lue dans le kit, comme le fait son CMakeLists (OSAI 22 :
    # ThemeManager accepte shell_major 15 à OSAI_VERSION_MAJOR).
    file(STRINGS "${LIGT_OSAI_SRC}/CMakeLists.txt" _osai_project REGEX "^[ \t]*VERSION[ \t]+[0-9]+\\.[0-9]+")
    if(_osai_project MATCHES "VERSION[ \t]+(([0-9]+)\\.[0-9]+\\.[0-9]+)")
        set(LIGT_OSAI_VERSION "${CMAKE_MATCH_1}")
        set(LIGT_OSAI_VERSION_MAJOR "${CMAKE_MATCH_2}")
    else()
        set(LIGT_OSAI_VERSION "22.0.0")
        set(LIGT_OSAI_VERSION_MAJOR 22)
    endif()
    target_compile_definitions(tst_osai_acceptance PRIVATE OSAI_VERSION="${LIGT_OSAI_VERSION}"
                               OSAI_VERSION_MAJOR=${LIGT_OSAI_VERSION_MAJOR})
    # Code d'OSAI compilé tel quel : ses avertissements ne sont pas les nôtres.
    set_source_files_properties(${LIGT_OSAI_SRC}/src/backend/ThemeManager.cpp ${LIGT_OSAI_SRC}/src/backend/CommandRunner.cpp
        PROPERTIES COMPILE_OPTIONS "-w")
    message(STATUS "LIGT : test d'acceptation OSAI ${LIGT_OSAI_VERSION} avec ${LIGT_OSAI_SRC}")
endif()
