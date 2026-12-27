cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_TOOLKIT_SOURCES
        AbstractSlider.cpp
        Button.cpp
        CanvasWidget.cpp
        ComposedImageWidget.cpp
        FloatingWidget.cpp
        FrameArt.cpp
        GridWidget.cpp
        Gui.cpp
        GuiTimer.cpp
        Label.cpp
        LineEdit.cpp
        ListWidget.cpp
        OvalButton.cpp
        ContainerWidget.cpp
        ImageWidget.cpp
        ScrollArea.cpp
        ScrollBar.cpp
        Shortcut.cpp
        Slider.cpp
        StackWidget.cpp
        TextListWidget.cpp
        TiledImageWidget.cpp
        Widget.cpp)

set(GUI_TOOLKIT_HEADERS
        ActionId.h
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
        KeyLookup.h
        Label.h
        LineEdit.h
        ListWidget.h
        OvalButton.h
        ContainerWidget.h
        ImageWidget.h
        ScrollArea.h
        ScrollBar.h
        Shortcut.h
        Slider.h
        StackWidget.h
        TextListWidget.h
        TiledImageWidget.h
        WheelNotches.h
        Widget.h)

add_library(gui_toolkit STATIC ${GUI_TOOLKIT_SOURCES} ${GUI_TOOLKIT_HEADERS})
target_check_style(gui_toolkit)

target_link_libraries(gui_toolkit PUBLIC library_layout library_image library_serialization library_signals engine utility)

if(OE_BUILD_TESTS)
    set(TEST_GUI_TOOLKIT_SOURCES
            Tests/AbstractSlider_ut.cpp
            Tests/Button_ut.cpp
            Tests/FloatingWidget_ut.cpp
            Tests/Gui_ut.cpp
            Tests/GuiTimer_ut.cpp
            Tests/Label_ut.cpp
            Tests/LineEdit_ut.cpp
            Tests/ListWidget_ut.cpp
            Tests/OvalButton_ut.cpp
            Tests/ContainerWidget_ut.cpp
            Tests/ScrollArea_ut.cpp
            Tests/ScrollBar_ut.cpp
            Tests/Slider_ut.cpp
            Tests/StackWidget_ut.cpp
            Tests/TextListWidget_ut.cpp)

    set(TEST_GUI_TOOLKIT_HEADERS
            Tests/GuiInput.h
            Tests/TestImage.h)

    add_library(test_gui_toolkit OBJECT ${TEST_GUI_TOOLKIT_SOURCES} ${TEST_GUI_TOOLKIT_HEADERS})
    target_link_libraries(test_gui_toolkit PUBLIC testing_unit gui_toolkit)

    target_check_style(test_gui_toolkit)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_gui_toolkit)
endif()
