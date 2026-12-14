cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_WIDGETS_SOURCES
        Button.cpp
        ComposedPicture.cpp
        FrameArt.cpp
        Gui.cpp
        Label.cpp
        LegacyBlock.cpp
        Panel.cpp
        Picture.cpp
        Slider.cpp
        Widget.cpp)

set(GUI_WIDGETS_HEADERS
        Button.h
        ComposedPicture.h
        FrameArt.h
        Gui.h
        Label.h
        LegacyBlock.h
        Panel.h
        Picture.h
        Slider.h
        Widget.h)

add_library(gui_widgets STATIC ${GUI_WIDGETS_SOURCES} ${GUI_WIDGETS_HEADERS})
target_check_style(gui_widgets)

target_link_libraries(gui_widgets PUBLIC library_layout library_image engine utility)
