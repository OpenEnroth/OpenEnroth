cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_SOURCES
        GUIFont.cpp
        GuiAdapters.cpp
        ProgramGui.cpp
        UiPresentation.cpp)

set(GUI_HEADERS
        GUIEnums.h
        GUIFont.h
        GuiAdapters.h
        ProgramGui.h
        UiPresentation.h)

add_library(gui STATIC ${GUI_SOURCES} ${GUI_HEADERS})
target_check_style(gui)

target_link_libraries(gui PUBLIC gui_screens gui_widgets gui_toolkit engine library_font library_signals utility)

add_subdirectory(Overlay)
add_subdirectory(Screens)
add_subdirectory(Toolkit)
add_subdirectory(Widgets)
