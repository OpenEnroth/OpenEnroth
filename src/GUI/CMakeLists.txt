cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_SOURCES
        GUIFont.cpp
        GUIProgressBar.cpp
        GUIWindow.cpp
        GuiAdapters.cpp
        UiPresentation.cpp)

set(GUI_HEADERS
        GUIDialogues.h
        GUIEnums.h
        GUIFont.h
        GUIProgressBar.h
        GUIWindow.h
        GuiAdapters.h
        UiPresentation.h)

add_library(gui STATIC ${GUI_SOURCES} ${GUI_HEADERS})
target_check_style(gui)

target_link_libraries(gui PUBLIC gui_screens gui_widgets gui_toolkit engine library_signals utility)

add_subdirectory(Overlay)
add_subdirectory(Screens)
add_subdirectory(Toolkit)
add_subdirectory(Widgets)
