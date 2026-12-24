cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_GAMESCREEN_SOURCES
        CharacterFace.cpp
        CharacterPortrait.cpp
        CharacterSlot.cpp
        FoodAndGoldCounters.cpp
        GameScreenOverlay.cpp
        GameViewport.cpp
        HirelingButton.cpp
        HirelingsRow.cpp
        MinimapCompass.cpp
        MinimapIcons.cpp
        MinimapView.cpp
        PartyBuffIcons.cpp
        ScreenColumn.cpp
        ScreenHotkeys.cpp
        ViewFrame.cpp
        ViewPanel.cpp
        ViewportIcons.cpp
        WorldButton.cpp
        WorldHotkeys.cpp)

set(GUI_UI_GAMESCREEN_HEADERS
        CharacterFace.h
        CharacterPortrait.h
        CharacterSlot.h
        FoodAndGoldCounters.h
        GameScreenOverlay.h
        GameViewport.h
        HirelingButton.h
        HirelingsRow.h
        MinimapCompass.h
        MinimapIcons.h
        MinimapView.h
        PartyBuffIcons.h
        ScreenColumn.h
        ScreenHotkeys.h
        ViewFrame.h
        ViewPanel.h
        ViewportIcons.h
        WorldButton.h
        WorldHotkeys.h)

add_library(gui_ui_gamescreen STATIC ${GUI_UI_GAMESCREEN_SOURCES} ${GUI_UI_GAMESCREEN_HEADERS})
target_check_style(gui_ui_gamescreen)

target_link_libraries(gui_ui_gamescreen PUBLIC gui_ui_popups gui_widgets engine utility)
