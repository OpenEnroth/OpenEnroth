cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_WIDGETS_SOURCES
        AbstractSlider.cpp
        Button.cpp
        CanvasPanel.cpp
        ComposedPicture.cpp
        FloatingPanel.cpp
        FrameArt.cpp
        GridPanel.cpp
        Gui.cpp
        GuiTimer.cpp
        HintArea.cpp
        Label.cpp
        LineEdit.cpp
        ListEntryButton.cpp
        ListPanel.cpp
        OvalButton.cpp
        Panel.cpp
        Picture.cpp
        ScrollBar.cpp
        Shortcut.cpp
        Slider.cpp
        StackPanel.cpp
        Widget.cpp)

set(GUI_WIDGETS_HEADERS
        AbstractSlider.h
        AutoRepeat.h
        Button.h
        CanvasPanel.h
        Clock.h
        ComposedPicture.h
        FloatingPanel.h
        FrameArt.h
        GridPanel.h
        Gui.h
        GuiTimer.h
        HintArea.h
        KeyLookup.h
        Label.h
        LineEdit.h
        ListEntryButton.h
        ListPanel.h
        OvalButton.h
        Panel.h
        Picture.h
        ScrollBar.h
        Shortcut.h
        Slider.h
        StackPanel.h
        WheelNotches.h
        Widget.h)

add_library(gui_widgets STATIC ${GUI_WIDGETS_SOURCES} ${GUI_WIDGETS_HEADERS})
target_check_style(gui_widgets)

target_link_libraries(gui_widgets PUBLIC library_layout library_image library_signals engine utility)

if(OE_BUILD_TESTS)
    set(TEST_GUI_WIDGETS_SOURCES
            Tests/AbstractSlider_ut.cpp
            Tests/Button_ut.cpp
            Tests/FloatingPanel_ut.cpp
            Tests/Gui_ut.cpp
            Tests/GuiTimer_ut.cpp
            Tests/HintArea_ut.cpp
            Tests/Label_ut.cpp
            Tests/LineEdit_ut.cpp
            Tests/ListPanel_ut.cpp
            Tests/OvalButton_ut.cpp
            Tests/Panel_ut.cpp
            Tests/ScrollBar_ut.cpp
            Tests/Slider_ut.cpp
            Tests/StackPanel_ut.cpp)

    set(TEST_GUI_WIDGETS_HEADERS
            Tests/GuiInput.h)

    add_library(test_gui_widgets OBJECT ${TEST_GUI_WIDGETS_SOURCES} ${TEST_GUI_WIDGETS_HEADERS})
    target_link_libraries(test_gui_widgets PUBLIC testing_unit gui_widgets)

    target_check_style(test_gui_widgets)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_gui_widgets)
endif()
