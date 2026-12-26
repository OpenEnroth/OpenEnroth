cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_SCREEN_SOURCES
        Screen.cpp
        ScreenDeleter.cpp
        ScreenPageWidget.cpp)

set(GUI_SCREEN_HEADERS
        PopupSource.h
        Screen.h
        ScreenDeleter.h
        ScreenPageWidget.h)

add_library(gui_screen STATIC ${GUI_SCREEN_SOURCES} ${GUI_SCREEN_HEADERS})
target_check_style(gui_screen)

target_link_libraries(gui_screen PUBLIC gui_widgets engine library_signals utility)
