cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_POPUPS_SOURCES
        CharacterPopup.cpp
        HirelingPopup.cpp
        ItemPopup.cpp
        MessagePopup.cpp
        MonsterDollWidget.cpp
        MonsterHealthBar.cpp
        MonsterPopup.cpp
        PartySpellsPopup.cpp
        Popup.cpp
        PopupBorder.cpp
        PopupFilter.cpp
        SkillPopup.cpp
        SpellPopup.cpp
        SpellRows.cpp
        StatPopup.cpp
        TextPopup.cpp)

set(GUI_UI_POPUPS_HEADERS
        CharacterPopup.h
        HirelingPopup.h
        ItemPopup.h
        MessagePopup.h
        MonsterDollWidget.h
        MonsterHealthBar.h
        MonsterPopup.h
        PartySpellsPopup.h
        Popup.h
        PopupBorder.h
        PopupFilter.h
        SkillPopup.h
        SpellPopup.h
        SpellRows.h
        StatPopup.h
        TextPopup.h)

add_library(gui_ui_popups STATIC ${GUI_UI_POPUPS_SOURCES} ${GUI_UI_POPUPS_HEADERS})
target_check_style(gui_ui_popups)

target_link_libraries(gui_ui_popups PUBLIC gui_screen gui_widgets engine utility)
