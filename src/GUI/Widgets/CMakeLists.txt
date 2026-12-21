cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_WIDGETS_SOURCES
        AbstractSlider.cpp
        Button.cpp
        CanvasPanel.cpp
        ComposedPicture.cpp
        FrameArt.cpp
        GridPanel.cpp
        Gui.cpp
        HintArea.cpp
        Label.cpp
        OvalButton.cpp
        Panel.cpp
        Picture.cpp
        ScrollBar.cpp
        Slider.cpp
        Widget.cpp)

set(GUI_WIDGETS_HEADERS
        AbstractSlider.h
        Button.h
        CanvasPanel.h
        ComposedPicture.h
        FrameArt.h
        GridPanel.h
        Gui.h
        HintArea.h
        Label.h
        OvalButton.h
        Panel.h
        Picture.h
        ScrollBar.h
        Slider.h
        Widget.h)

add_library(gui_widgets STATIC ${GUI_WIDGETS_SOURCES} ${GUI_WIDGETS_HEADERS})
target_check_style(gui_widgets)

target_link_libraries(gui_widgets PUBLIC library_layout library_image library_signals engine utility)
