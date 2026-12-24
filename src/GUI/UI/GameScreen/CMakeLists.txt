cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_GAMESCREEN_SOURCES
        CharacterSlot.cpp
        FoodAndGoldCounters.cpp
        GameViewport.cpp
        HirelingButton.cpp
        HudPanel.cpp
        MinimapCompass.cpp
        MinimapIcons.cpp
        MinimapView.cpp
        PartyBuffIcons.cpp
        ViewFrame.cpp
        ViewportIcons.cpp
        WorldHotkeys.cpp)

set(GUI_UI_GAMESCREEN_HEADERS
        CharacterSlot.h
        FoodAndGoldCounters.h
        GameViewport.h
        HirelingButton.h
        HudPanel.h
        MinimapCompass.h
        MinimapIcons.h
        MinimapView.h
        PartyBuffIcons.h
        ViewFrame.h
        ViewportIcons.h
        WorldHotkeys.h)

add_library(gui_ui_gamescreen STATIC ${GUI_UI_GAMESCREEN_SOURCES} ${GUI_UI_GAMESCREEN_HEADERS})
target_check_style(gui_ui_gamescreen)

target_link_libraries(gui_ui_gamescreen PUBLIC gui_widgets engine utility)
