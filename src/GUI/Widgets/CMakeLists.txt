cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_WIDGETS_SOURCES
        AbstractSlider.cpp
        Button.cpp
        CanvasWidget.cpp
        ComposedImageWidget.cpp
        FloatingWidget.cpp
        FrameArt.cpp
        GridWidget.cpp
        Gui.cpp
        GuiTimer.cpp
        HintArea.cpp
        Label.cpp
        LineEdit.cpp
        ListEntryButton.cpp
        ListWidget.cpp
        OvalButton.cpp
        ContainerWidget.cpp
        ImageWidget.cpp
        ScrollBar.cpp
        Shortcut.cpp
        Slider.cpp
        StackWidget.cpp
        Widget.cpp)

set(GUI_WIDGETS_HEADERS
        AbstractSlider.h
        AutoRepeat.h
        Button.h
        CanvasWidget.h
        Clock.h
        ComposedImageWidget.h
        FloatingWidget.h
        FrameArt.h
        GridWidget.h
        Gui.h
        GuiTimer.h
        HintArea.h
        KeyLookup.h
        Label.h
        LineEdit.h
        ListEntryButton.h
        ListWidget.h
        OvalButton.h
        ContainerWidget.h
        ImageWidget.h
        ScrollBar.h
        Shortcut.h
        Slider.h
        StackWidget.h
        WheelNotches.h
        Widget.h)

add_library(gui_widgets STATIC ${GUI_WIDGETS_SOURCES} ${GUI_WIDGETS_HEADERS})
target_check_style(gui_widgets)

target_link_libraries(gui_widgets PUBLIC library_layout library_image library_signals engine utility)

if(OE_BUILD_TESTS)
    set(TEST_GUI_WIDGETS_SOURCES
            Tests/AbstractSlider_ut.cpp
            Tests/Button_ut.cpp
            Tests/FloatingWidget_ut.cpp
            Tests/Gui_ut.cpp
            Tests/GuiTimer_ut.cpp
            Tests/HintArea_ut.cpp
            Tests/Label_ut.cpp
            Tests/LineEdit_ut.cpp
            Tests/ListWidget_ut.cpp
            Tests/OvalButton_ut.cpp
            Tests/ContainerWidget_ut.cpp
            Tests/ScrollBar_ut.cpp
            Tests/Slider_ut.cpp
            Tests/StackWidget_ut.cpp)

    set(TEST_GUI_WIDGETS_HEADERS
            Tests/GuiInput.h)

    add_library(test_gui_widgets OBJECT ${TEST_GUI_WIDGETS_SOURCES} ${TEST_GUI_WIDGETS_HEADERS})
    target_link_libraries(test_gui_widgets PUBLIC testing_unit gui_widgets)

    target_check_style(test_gui_widgets)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_gui_widgets)
endif()
