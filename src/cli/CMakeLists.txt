# ligt-cli : construction, validation et aperçus en ligne de commande.
add_executable(ligt-cli main.cpp)
target_link_libraries(ligt-cli PRIVATE ligt_render ligt_core ligt_flags Qt6::Gui)
if(WIN32)
    set_target_properties(ligt-cli PROPERTIES OUTPUT_NAME ligt-cli)
endif()
ligt_deploy_qt(ligt-cli)
install(TARGETS ligt-cli RUNTIME DESTINATION .)
