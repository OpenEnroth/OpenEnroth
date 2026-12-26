cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_WIDGETS_SOURCES
        PaperdollWidget.cpp)

set(GUI_WIDGETS_HEADERS
        PaperdollWidget.h)

add_library(gui_widgets STATIC ${GUI_WIDGETS_SOURCES} ${GUI_WIDGETS_HEADERS})
target_check_style(gui_widgets)

target_link_libraries(gui_widgets PUBLIC engine utility)
