cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_UI_DIALOGUE_SOURCES
        AnyKeyButton.cpp
        BranchlessDialogueScreen.cpp
        ColumnPageWidget.cpp
        DialogueScreen.cpp
        DialogueTextWidget.cpp
        NPCTopics.cpp
        NpcPortraitWidget.cpp
        TopicListWidget.cpp
        YesNoWidget.cpp)

set(GUI_UI_DIALOGUE_HEADERS
        AnyKeyButton.h
        BranchlessDialogueScreen.h
        ColumnPageWidget.h
        DialogueScreen.h
        DialogueTextWidget.h
        NPCTopics.h
        NpcPortraitWidget.h
        TopicListWidget.h
        YesNoWidget.h)

add_library(gui_ui_dialogue STATIC ${GUI_UI_DIALOGUE_SOURCES} ${GUI_UI_DIALOGUE_HEADERS})
target_check_style(gui_ui_dialogue)

target_link_libraries(gui_ui_dialogue PUBLIC gui_ui_gamescreen gui_ui_popups gui_screen gui_widgets engine utility)
