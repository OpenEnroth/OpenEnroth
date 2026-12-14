cmake_minimum_required(VERSION 3.24 FATAL_ERROR)

set(BIN_FONTTOOL_SOURCES
        Diff.cpp
        FontFiles.cpp
        FontTool.cpp
        FontToolOptions.cpp
        FreeTypeFace.cpp
        Render.cpp
        Search.cpp)

set(BIN_FONTTOOL_HEADERS
        Diff.h
        FontFiles.h
        FontToolOptions.h
        FreeTypeFace.h
        Render.h
        Search.h)

if(NOT OE_BUILD_PLATFORM STREQUAL "android")
    add_executable(FontTool ${BIN_FONTTOOL_SOURCES} ${BIN_FONTTOOL_HEADERS})
    target_link_libraries(FontTool PUBLIC
            bin_lodtool_archive
            library_font
            library_font_bdf
            library_lod_formats
            library_image
            library_magic
            library_cli
            utility
            freetype)
    target_check_style(FontTool)
endif()
