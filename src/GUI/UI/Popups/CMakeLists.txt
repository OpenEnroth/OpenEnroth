cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_POPUPS_SOURCES
        ItemPopup.cpp
        MonsterPopup.cpp
        ParchmentBox.cpp
        PartyPopups.cpp
        PopupBorder.cpp
        PopupBox.cpp
        PopupFilter.cpp
        SkillPopup.cpp
        SpellPopup.cpp
        StatPopup.cpp
        TextPopup.cpp)

set(GUI_UI_POPUPS_HEADERS
        ItemPopup.h
        MonsterPopup.h
        ParchmentBox.h
        PartyPopups.h
        PopupBorder.h
        PopupBox.h
        PopupFilter.h
        PopupSource.h
        SkillPopup.h
        SpellPopup.h
        StatPopup.h
        TextPopup.h)

add_library(gui_ui_popups STATIC ${GUI_UI_POPUPS_SOURCES} ${GUI_UI_POPUPS_HEADERS})
target_check_style(gui_ui_popups)

target_link_libraries(gui_ui_popups PUBLIC gui_widgets engine utility)
