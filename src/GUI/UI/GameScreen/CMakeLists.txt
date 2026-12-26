cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_GAMESCREEN_SOURCES
        MinimapWidget.cpp)

set(GUI_UI_GAMESCREEN_HEADERS
        MinimapWidget.h)

add_library(gui_ui_gamescreen STATIC ${GUI_UI_GAMESCREEN_SOURCES} ${GUI_UI_GAMESCREEN_HEADERS})
target_check_style(gui_ui_gamescreen)

target_link_libraries(gui_ui_gamescreen PUBLIC utility)
