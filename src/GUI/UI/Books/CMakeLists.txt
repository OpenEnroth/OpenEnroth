cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_BOOKS_SOURCES
        AutonotesBookScreen.cpp
        BookScreen.cpp
        CalendarBookScreen.cpp
        JournalBookScreen.cpp
        LloydsBeaconBookScreen.cpp
        MapBookScreen.cpp
        MapBookWidget.cpp
        QuestBookScreen.cpp
        SpellbookScreen.cpp
        SpellbookWidget.cpp
        TownPortalBookScreen.cpp)

set(GUI_UI_BOOKS_HEADERS
        AutonotesBookScreen.h
        BookScreen.h
        CalendarBookScreen.h
        JournalBookScreen.h
        LloydsBeaconBookScreen.h
        MapBookScreen.h
        MapBookWidget.h
        QuestBookScreen.h
        SpellbookScreen.h
        SpellbookWidget.h
        TownPortalBookScreen.h)

add_library(gui_ui_books STATIC ${GUI_UI_BOOKS_SOURCES} ${GUI_UI_BOOKS_HEADERS})
target_check_style(gui_ui_books)

target_link_libraries(gui_ui_books PUBLIC gui_ui_gamescreen gui_screen gui_widgets engine engine_spells utility)
