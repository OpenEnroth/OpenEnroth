cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_CHARACTER_SOURCES
        CharacterScreen.cpp
        ChestScreen.cpp
        InventoryGridWidget.cpp
        InventoryWidget.cpp
        ItemGrid.cpp
        ItemTargetScreen.cpp
        PaperdollClickWidget.cpp
        PaperdollWidget.cpp
        QuickReferenceScreen.cpp)

set(GUI_UI_CHARACTER_HEADERS
        CharacterScreen.h
        ChestScreen.h
        InventoryGridWidget.h
        InventoryWidget.h
        ItemGrid.h
        ItemTargetScreen.h
        PaperdollClickWidget.h
        PaperdollWidget.h
        QuickReferenceScreen.h)

add_library(gui_ui_character STATIC ${GUI_UI_CHARACTER_SOURCES} ${GUI_UI_CHARACTER_HEADERS})
target_check_style(gui_ui_character)

target_link_libraries(gui_ui_character PUBLIC gui_ui_gamescreen gui_ui_popups gui_screen gui_widgets engine engine_spells utility)
