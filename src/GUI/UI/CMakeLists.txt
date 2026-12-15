cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_SOURCES
        BuffIconRedraw.cpp
        InventoryGrid.cpp
        ItemGrid.cpp
        NPCTopics.cpp
        UISpellbook.cpp
        UIBooks.cpp
        UICharacter.cpp
        UIChest.cpp
        UICredits.cpp
        UIDialogue.cpp
        UIBranchlessDialogue.cpp
        UIGame.cpp
        UIGameScreen.cpp
        UIGameOver.cpp
        UIHouses.cpp
        UIInventory.cpp
        UIMainMenu.cpp
        UIPainting.cpp
        UIPartyCreation.cpp
        UIPopup.cpp
        UIQuickReference.cpp
        UIRest.cpp
        UISaveLoad.cpp
        UISpell.cpp
        UIStatusBar.cpp
        UITransition.cpp
        UIMessageScroll.cpp)

set(GUI_UI_HEADERS
        BuffIconRedraw.h
        InventoryGrid.h
        ItemGrid.h
        NPCTopics.h
        UISpellbook.h
        UIBooks.h
        UICharacter.h
        UIChest.h
        UICredits.h
        UIDialogue.h
        UIBranchlessDialogue.h
        UIGame.h
        UIGameScreen.h
        UIGameOver.h
        UIHouseEnums.h
        UIHouses.h
        UIInventory.h
        UIMainMenu.h
        UIPainting.h
        UIPartyCreation.h
        UIPopup.h
        UIQuickReference.h
        UIRest.h
        UISaveLoad.h
        UISpell.h
        UIStatusBar.h
        UITransition.h
        UIMessageScroll.h)

add_library(gui_ui STATIC ${GUI_UI_SOURCES} ${GUI_UI_HEADERS})
target_check_style(gui_ui)

target_link_libraries(gui_ui
        PUBLIC
        gui_ui_books
        gui_ui_houses
        gui_widgets
        arcomage
        core_serialization
        engine_spells
        library_pixel_art
        utility)

add_subdirectory(Books)
add_subdirectory(Houses)
