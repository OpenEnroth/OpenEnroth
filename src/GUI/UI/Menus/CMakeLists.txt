cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_MENUS_SOURCES
        CertificateWidget.cpp
        CreditsScreen.cpp
        CreditsWidget.cpp
        FullScreenImageWidget.cpp
        FullScreenLoadingBar.cpp
        GameMenuScreen.cpp
        GameOverScreen.cpp
        KeyBindingButton.cpp
        KeyBindingsScreen.cpp
        LoadGameScreen.cpp
        LoadingBar.cpp
        MainMenuScreen.cpp
        MenuScreen.cpp
        MovieScreen.cpp
        MovieSkipWidget.cpp
        OptionBindings.cpp
        OptionsScreen.cpp
        PaintingPlacement.cpp
        PartyCreationScreen.cpp
        PartyStatsWidget.cpp
        SaveGameScreen.cpp
        SaveLoadScreen.cpp
        SaveSlotListWidget.cpp
        ScrollingSkyWidget.cpp
        VideoOptionsScreen.cpp)

set(GUI_UI_MENUS_HEADERS
        CertificateWidget.h
        CreditsScreen.h
        CreditsWidget.h
        FullScreenImageWidget.h
        FullScreenLoadingBar.h
        GameMenuScreen.h
        GameOverScreen.h
        KeyBindingButton.h
        KeyBindingsScreen.h
        LoadGameScreen.h
        LoadingBar.h
        MainMenuScreen.h
        MenuScreen.h
        MovieScreen.h
        MovieSkipWidget.h
        OptionBindings.h
        OptionsScreen.h
        PaintingPlacement.h
        PartyCreationScreen.h
        PartyStatsWidget.h
        SaveGameScreen.h
        SaveLoadScreen.h
        SaveSlotListWidget.h
        ScrollingSkyWidget.h
        VideoOptionsScreen.h)

add_library(gui_ui_menus STATIC ${GUI_UI_MENUS_SOURCES} ${GUI_UI_MENUS_HEADERS})
target_check_style(gui_ui_menus)

target_link_libraries(gui_ui_menus PUBLIC gui_ui_dialogue gui_ui_gamescreen gui_screen gui_widgets core_serialization engine utility)
