# Options de compilation communes à toutes les cibles LIGT.
add_library(ligt_flags INTERFACE)

if(MSVC)
    # /utf-8 : chaînes françaises ; /permissive- : C++ standard ; /Zc:__cplusplus pour Qt.
    target_compile_options(ligt_flags INTERFACE
        /W4 /permissive- /utf-8 /Zc:__cplusplus /Zc:preprocessor /MP
        $<$<CONFIG:Release,RelWithDebInfo>:/O2 /Oi /Gy /GL /fp:fast>)
    target_link_options(ligt_flags INTERFACE
        $<$<CONFIG:Release,RelWithDebInfo>:/LTCG /OPT:REF /OPT:ICF>)
    target_compile_definitions(ligt_flags INTERFACE
        NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(ligt_flags INTERFACE
        -Wall -Wextra -Wpedantic -Wno-missing-field-initializers
        $<$<CONFIG:Release,RelWithDebInfo>:-O2>)
    if(WIN32)
        target_compile_definitions(ligt_flags INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
    endif()
endif()

target_compile_definitions(ligt_flags INTERFACE LIGT_VERSION="${PROJECT_VERSION}")
