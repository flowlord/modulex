# ligt.exe : application graphique (Qt 6 Widgets, Windows 10/11 x64).
qt_add_executable(ligt WIN32
    main.cpp
    MainWindow.cpp MainWindow.h
    RenderService.cpp RenderService.h
    ParamForm.cpp ParamForm.h
    PalettePanel.cpp PalettePanel.h
    IconsPanel.cpp IconsPanel.h
    PreviewView.cpp PreviewView.h)
target_link_libraries(ligt PRIVATE ligt_render ligt_core ligt_flags Qt6::Widgets Qt6::Concurrent)
if(WIN32)
    target_link_libraries(ligt PRIVATE dwmapi)
    set_target_properties(ligt PROPERTIES OUTPUT_NAME LIGT)
endif()
# Bibliothèques Qt à côté de LIGT.exe : lancement direct depuis <build>/bin.
ligt_deploy_qt(ligt)
# Les deux windeployqt écrivent les mêmes DLL dans <build>/bin : ligt-cli est
# construit (et déployé) d'abord, jamais en même temps.
if(WIN32 AND LIGT_DEPLOY_QT AND TARGET ligt-cli)
    add_dependencies(ligt ligt-cli)
endif()
install(TARGETS ligt RUNTIME DESTINATION .)
