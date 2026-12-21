cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_SOURCES
        CommandHandler.cpp
        GUIEnums.cpp
        GUIFont.cpp
        GUIProgressBar.cpp
        GUIMessageQueue.cpp
        GUIWindow.cpp
        LoadingBar.cpp
        UiPresentation.cpp)

set(GUI_HEADERS
        CommandHandler.h
        GUIDialogues.h
        GUIEnums.h
        GUIFont.h
        GUIProgressBar.h
        GUIMessageQueue.h
        GUIWindow.h
        LoadingBar.h
        UiPresentation.h)

add_library(gui STATIC ${GUI_SOURCES} ${GUI_HEADERS})
target_check_style(gui)

target_link_libraries(gui PUBLIC gui_ui gui_widgets engine library_signals library_truetype utility)

add_subdirectory(UI)
add_subdirectory(Widgets)
add_subdirectory(Overlay)
