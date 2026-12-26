cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

add_library(gui_ui INTERFACE)
target_link_libraries(gui_ui
        INTERFACE
        gui_ui_books
        gui_ui_character
        gui_ui_dialogue
        gui_ui_gamescreen
        gui_ui_houses
        gui_ui_menus
        gui_ui_popups)

add_subdirectory(Books)
add_subdirectory(Character)
add_subdirectory(Dialogue)
add_subdirectory(GameScreen)
add_subdirectory(Houses)
add_subdirectory(Menus)
add_subdirectory(Popups)
