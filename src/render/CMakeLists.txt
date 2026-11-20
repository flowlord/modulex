# Choix du moteur de rendu (Direct3D 11 sous Windows, CPU de référence sinon).
add_library(ligt_render STATIC RendererFactory.cpp RendererFactory.h)
target_include_directories(ligt_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ligt_render PUBLIC ligt_core PRIVATE ligt_flags)
if(WIN32)
    target_link_libraries(ligt_render PUBLIC ligt_gpu)
    target_compile_definitions(ligt_render PRIVATE LIGT_WITH_D3D11)
endif()
