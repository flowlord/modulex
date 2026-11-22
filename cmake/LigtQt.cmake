# LigtQt.cmake — Qt 6 sans réglage manuel sous Windows, et exécutables prêts
# à lancer depuis <build>/bin.
#
# 1. ligt_find_qt() : si Qt 6 n'est pas trouvé (CMAKE_PREFIX_PATH absent ou
#    faux), cherche les installations standard (C:/Qt/<version>/msvc*_64,
#    variables QTDIR, QT_ROOT_DIR, Qt6_DIR) et retient la plus récente. Une
#    installation MinGW seule est refusée avec un message clair : LIGT se
#    compile avec Visual Studio (MSVC), dont l'ABI est incompatible avec MinGW.
# 2. ligt_deploy_qt(<cible>) : windeployqt après chaque construction ; les DLL
#    et plugins Qt sont copiés à côté de l'exécutable, qui se lance alors par
#    un double-clic (plus d'erreur « Qt6Widgets.dll est introuvable »).

option(LIGT_DEPLOY_QT "Windows : copier les bibliothèques Qt à côté des exécutables après chaque construction" ON)

function(_ligt_qt_kits out)
    set(kits)
    foreach(var QTDIR QT_ROOT_DIR)
        if(DEFINED ENV{${var}} AND EXISTS "$ENV{${var}}/lib/cmake/Qt6/Qt6Config.cmake")
            list(APPEND kits "$ENV{${var}}")
        endif()
    endforeach()
    set(bases "C:/Qt" "D:/Qt")
    if(DEFINED ENV{USERPROFILE})
        list(APPEND bases "$ENV{USERPROFILE}/Qt")
    endif()
    foreach(base IN LISTS bases)
        file(TO_CMAKE_PATH "${base}" base)
        if(IS_DIRECTORY "${base}")
            file(GLOB found LIST_DIRECTORIES true "${base}/6.*/msvc*_64")
            list(SORT found COMPARE NATURAL ORDER DESCENDING)
            list(APPEND kits ${found})
        endif()
    endforeach()
    set(${out} ${kits} PARENT_SCOPE)
endfunction()

function(_ligt_qt_mingw_only_error)
    set(mingw)
    foreach(base "C:/Qt" "D:/Qt")
        if(IS_DIRECTORY "${base}")
            file(GLOB found LIST_DIRECTORIES true "${base}/6.*/mingw*")
            list(APPEND mingw ${found})
        endif()
    endforeach()
    set(how
        "Installez la variante MSVC : lancez C:/Qt/MaintenanceTool.exe, « Ajouter ou supprimer des composants », "
        "puis sous Qt 6.x cochez « MSVC 2022 64-bit » (compatible Visual Studio 2022 et 2026) et "
        "« Additional Libraries > Qt Image Formats ». Relancez ensuite : cmake --preset windows-release")
    if(mingw)
        string(REPLACE ";" ", " mingw "${mingw}")
        message(FATAL_ERROR "Qt 6 a été trouvé uniquement en version MinGW (${mingw}). "
                            "LIGT se compile avec Visual Studio (MSVC) : les bibliothèques MinGW ne peuvent pas être liées.\n"
                            ${how})
    endif()
    message(FATAL_ERROR "Qt 6 (6.5 ou plus récent, variante MSVC 64 bits) est introuvable. "
                        "Indiquez son dossier, par exemple -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64, ou installez-le.\n"
                        ${how})
endfunction()

macro(ligt_find_qt)
    if(WIN32)
        find_package(Qt6 6.5 QUIET COMPONENTS Core)
        if(NOT Qt6_FOUND)
            _ligt_qt_kits(_ligt_kits)
            foreach(_kit IN LISTS _ligt_kits)
                if(EXISTS "${_kit}/lib/cmake/Qt6/Qt6Config.cmake")
                    message(STATUS "LIGT : Qt trouvé automatiquement dans ${_kit}")
                    list(PREPEND CMAKE_PREFIX_PATH "${_kit}")
                    set(CMAKE_PREFIX_PATH "${CMAKE_PREFIX_PATH}" CACHE STRING "Dossiers de recherche (Qt)" FORCE)
                    unset(Qt6_DIR CACHE)
                    unset(Qt6Core_DIR CACHE)
                    break()
                endif()
            endforeach()
            find_package(Qt6 6.5 QUIET COMPONENTS Core)
            if(NOT Qt6_FOUND)
                _ligt_qt_mingw_only_error()
            endif()
        endif()
        # Compilateur MSVC avec un Qt MinGW : l'édition de liens échouerait plus
        # loin avec des messages obscurs ; on l'explique ici.
        if(MSVC AND Qt6_DIR MATCHES "[Mm][Ii][Nn][Gg][Ww]")
            _ligt_qt_mingw_only_error()
        endif()
    endif()
endmacro()

# Dossier bin de Qt (DLL), pour windeployqt et le PATH des tests.
function(ligt_qt_bin_dir out)
    if(QT6_INSTALL_PREFIX AND QT6_INSTALL_BINS)
        set(dir "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")
    else()
        get_filename_component(dir "${Qt6_DIR}/../../../bin" ABSOLUTE)
    endif()
    set(${out} "${dir}" PARENT_SCOPE)
endfunction()

function(ligt_deploy_qt target)
    if(NOT WIN32 OR NOT LIGT_DEPLOY_QT)
        return()
    endif()
    ligt_qt_bin_dir(qt_bin)
    find_program(LIGT_WINDEPLOYQT windeployqt HINTS "${qt_bin}" NO_DEFAULT_PATH)
    if(NOT LIGT_WINDEPLOYQT)
        find_program(LIGT_WINDEPLOYQT windeployqt)
    endif()
    if(NOT LIGT_WINDEPLOYQT)
        message(WARNING "windeployqt introuvable : ajoutez ${qt_bin} au PATH pour lancer ${target}.")
        return()
    endif()
    # Même tri que le paquet (tools/package-windows.ps1) ; le runtime Visual C++
    # du poste de développement suffit dans le dossier de construction.
    set(args --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime --verbose 0)
    if(Qt6_VERSION VERSION_GREATER_EQUAL 6.8)
        list(APPEND args --no-system-dxc-compiler --skip-plugin-types generic,networkinformation,tls)
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${LIGT_WINDEPLOYQT}" ${args} "$<TARGET_FILE:${target}>"
        COMMENT "windeployqt : bibliothèques Qt copiées à côté de $<TARGET_FILE_NAME:${target}>"
        VERBATIM)
endfunction()
