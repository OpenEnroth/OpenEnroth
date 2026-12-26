cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_POPUPS_SOURCES
        MonsterHealthBar.cpp)

set(GUI_UI_POPUPS_HEADERS
        MonsterHealthBar.h)

add_library(gui_ui_popups STATIC ${GUI_UI_POPUPS_SOURCES} ${GUI_UI_POPUPS_HEADERS})
target_check_style(gui_ui_popups)

target_link_libraries(gui_ui_popups PUBLIC utility)
