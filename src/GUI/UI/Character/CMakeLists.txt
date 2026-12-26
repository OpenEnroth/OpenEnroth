cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_CHARACTER_SOURCES
        PaperdollWidget.cpp)

set(GUI_UI_CHARACTER_HEADERS
        PaperdollWidget.h)

add_library(gui_ui_character STATIC ${GUI_UI_CHARACTER_SOURCES} ${GUI_UI_CHARACTER_HEADERS})
target_check_style(gui_ui_character)

target_link_libraries(gui_ui_character PUBLIC utility)
