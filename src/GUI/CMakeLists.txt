cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_SOURCES
        FullScreenLoadingBar.cpp
        GUIFont.cpp
        GUIProgressBar.cpp
        GUIWindow.cpp
        Screen.cpp
        ScreenPageWidget.cpp
        GuiAdapters.cpp
        LoadingBar.cpp
        UiPresentation.cpp)

set(GUI_HEADERS
        FullScreenLoadingBar.h
        GUIDialogues.h
        GUIEnums.h
        GUIFont.h
        GUIProgressBar.h
        GUIWindow.h
        Screen.h
        ScreenPageWidget.h
        GuiAdapters.h
        LoadingBar.h
        UiPresentation.h)

add_library(gui STATIC ${GUI_SOURCES} ${GUI_HEADERS})
target_check_style(gui)

target_link_libraries(gui PUBLIC gui_ui gui_widgets engine library_signals utility)

add_subdirectory(UI)
add_subdirectory(Widgets)
add_subdirectory(Overlay)
