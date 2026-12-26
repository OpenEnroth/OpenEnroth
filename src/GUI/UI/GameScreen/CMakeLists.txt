cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_GAMESCREEN_SOURCES
        CharacterPortraitWidget.cpp
        CharacterButton.cpp
        CharacterWidget.cpp
        FoodAndGoldWidget.cpp
        InGameScreen.cpp
        ViewportWidget.cpp
        HirelingButton.cpp
        HirelingsWidget.cpp
        MinimapCompassWidget.cpp
        MinimapIconsWidget.cpp
        MinimapWidget.cpp
        PartyBuffsWidget.cpp
        RightColumnWidget.cpp
        SharedShortcuts.cpp
        ViewFrameWidget.cpp
        ViewPanelWidget.cpp
        ViewportIconsWidget.cpp
        ViewportClickWidget.cpp
        WorldShortcuts.cpp)

set(GUI_UI_GAMESCREEN_HEADERS
        CharacterPortraitWidget.h
        CharacterButton.h
        CharacterWidget.h
        FoodAndGoldWidget.h
        InGameScreen.h
        ViewportWidget.h
        HirelingButton.h
        HirelingsWidget.h
        MinimapCompassWidget.h
        MinimapIconsWidget.h
        MinimapWidget.h
        PartyBuffsWidget.h
        RightColumnWidget.h
        SharedShortcuts.h
        ViewFrameWidget.h
        ViewPanelWidget.h
        ViewportIconsWidget.h
        ViewportClickWidget.h
        WorldShortcuts.h)

add_library(gui_ui_gamescreen STATIC ${GUI_UI_GAMESCREEN_SOURCES} ${GUI_UI_GAMESCREEN_HEADERS})
target_check_style(gui_ui_gamescreen)

target_link_libraries(gui_ui_gamescreen PUBLIC gui_ui_popups gui_widgets engine utility)
