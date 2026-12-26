cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_GAMESCREEN_SOURCES
        CharacterButton.cpp
        CharacterPortraitWidget.cpp
        CharacterWidget.cpp
        EntryExitScreen.cpp
        FoodAndGoldWidget.cpp
        GameScreen.cpp
        GameUi.cpp
        HirelingButton.cpp
        HirelingsWidget.cpp
        InGameScreen.cpp
        MinimapCompassWidget.cpp
        MinimapIconsWidget.cpp
        MinimapWidget.cpp
        PartyBuffsWidget.cpp
        RestScreen.cpp
        RightColumnWidget.cpp
        SharedShortcuts.cpp
        SpellTargetScreen.cpp
        StatusBar.cpp
        TransitionScreen.cpp
        TravelScreen.cpp
        ViewFrameWidget.cpp
        ViewPanelWidget.cpp
        ViewportClickWidget.cpp
        ViewportIconsWidget.cpp
        ViewportWidget.cpp
        WorldShortcuts.cpp
        WorldTargetScreen.cpp)

set(GUI_UI_GAMESCREEN_HEADERS
        CharacterButton.h
        CharacterPortraitWidget.h
        CharacterWidget.h
        EntryExitScreen.h
        FoodAndGoldWidget.h
        GameScreen.h
        GameUi.h
        HirelingButton.h
        HirelingsWidget.h
        InGameScreen.h
        MinimapCompassWidget.h
        MinimapIconsWidget.h
        MinimapWidget.h
        PartyBuffsWidget.h
        RestScreen.h
        RightColumnWidget.h
        SharedShortcuts.h
        SpellTargetScreen.h
        StatusBar.h
        TransitionScreen.h
        TravelScreen.h
        ViewFrameWidget.h
        ViewPanelWidget.h
        ViewportClickWidget.h
        ViewportIconsWidget.h
        ViewportWidget.h
        WorldShortcuts.h
        WorldTargetScreen.h)

add_library(gui_ui_gamescreen STATIC ${GUI_UI_GAMESCREEN_SOURCES} ${GUI_UI_GAMESCREEN_HEADERS})
target_check_style(gui_ui_gamescreen)

target_link_libraries(gui_ui_gamescreen PUBLIC gui_ui_popups gui_screen gui_widgets engine utility)
