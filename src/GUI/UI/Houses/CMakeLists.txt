cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_HOUSES_SOURCES
        AlchemyShopScreen.cpp
        ArmorShopScreen.cpp
        BankScreen.cpp
        HouseMovieWidget.cpp
        HousePageWidget.cpp
        HouseScreen.cpp
        HouseSpeakersWidget.cpp
        JailScreen.cpp
        MagicAlchemyShopScreen.cpp
        MagicGuildScreen.cpp
        MagicShopScreen.cpp
        MercenaryGuildScreen.cpp
        ShopItemVariation.cpp
        ShopScreen.cpp
        ShopShelvesWidget.cpp
        TavernScreen.cpp
        TempleScreen.cpp
        TownHallScreen.cpp
        TrainingScreen.cpp
        TransportScreen.cpp
        WeaponShopScreen.cpp)

set(GUI_UI_HOUSES_HEADERS
        AlchemyShopScreen.h
        ArmorShopScreen.h
        BankScreen.h
        HouseEnums.h
        HouseMovieWidget.h
        HousePageWidget.h
        HouseScreen.h
        HouseSpeakersWidget.h
        JailScreen.h
        MagicAlchemyShopScreen.h
        MagicGuildScreen.h
        MagicShopScreen.h
        MercenaryGuildScreen.h
        ShopItemVariation.h
        ShopScreen.h
        ShopShelvesWidget.h
        TavernScreen.h
        TempleScreen.h
        TownHallScreen.h
        TrainingScreen.h
        TransportScreen.h
        WeaponShopScreen.h)

add_library(gui_ui_houses STATIC ${GUI_UI_HOUSES_SOURCES} ${GUI_UI_HOUSES_HEADERS})
target_check_style(gui_ui_houses)

target_link_libraries(gui_ui_houses PUBLIC gui_ui_dialogue gui_ui_gamescreen gui_screen gui_widgets arcomage engine engine_graphics utility)
