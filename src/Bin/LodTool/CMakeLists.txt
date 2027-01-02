cmake_minimum_required(VERSION 3.24 FATAL_ERROR)

set(BIN_LODTOOL_SOURCES
        LodTool.cpp
        LodToolOptions.cpp)

set(BIN_LODTOOL_HEADERS
        LodToolOptions.h)

if(NOT OE_BUILD_PLATFORM STREQUAL "android")
    add_executable(LodTool ${BIN_LODTOOL_SOURCES} ${BIN_LODTOOL_HEADERS})
    target_link_libraries(LodTool PUBLIC
            core_licenses
            library_filesystem_lod
            library_lod_formats
            library_font
            library_image
            library_magic
            library_cli
            utility)
    target_check_style(LodTool)
endif()
