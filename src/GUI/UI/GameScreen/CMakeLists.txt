cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_GAMESCREEN_SOURCES
        CharacterPortrait.cpp
        CharacterSlot.cpp
        FoodAndGoldCounters.cpp
        GameViewport.cpp
        HirelingButton.cpp
        HirelingsRow.cpp
        HudPanel.cpp
        MinimapCompass.cpp
        MinimapIcons.cpp
        MinimapView.cpp
        PartyBuffIcons.cpp
        ScreenColumn.cpp
        ScreenHotkeys.cpp
        ViewFrame.cpp
        ViewPanel.cpp
        ViewportIcons.cpp
        WorldHotkeys.cpp)

set(GUI_UI_GAMESCREEN_HEADERS
        CharacterPortrait.h
        CharacterSlot.h
        FoodAndGoldCounters.h
        GameViewport.h
        HirelingButton.h
        HirelingsRow.h
        HudPanel.h
        MinimapCompass.h
        MinimapIcons.h
        MinimapView.h
        PartyBuffIcons.h
        ScreenColumn.h
        ScreenHotkeys.h
        ViewFrame.h
        ViewPanel.h
        ViewportIcons.h
        WorldHotkeys.h)

add_library(gui_ui_gamescreen STATIC ${GUI_UI_GAMESCREEN_SOURCES} ${GUI_UI_GAMESCREEN_HEADERS})
target_check_style(gui_ui_gamescreen)

target_link_libraries(gui_ui_gamescreen PUBLIC gui_widgets engine utility)
