cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_FONT_SOURCES
        Font.cpp
        FontBuilder.cpp
        FontSheet.cpp
        Shadow.cpp)

set(LIBRARY_FONT_HEADERS
        Font.h
        FontBuilder.h
        FontSheet.h
        Shadow.h)

add_library(library_font STATIC ${LIBRARY_FONT_SOURCES} ${LIBRARY_FONT_HEADERS})
target_link_libraries(library_font PUBLIC library_image library_lod_formats utility)
target_check_style(library_font)

if(OE_BUILD_TOOLS AND NOT OE_BUILD_PLATFORM STREQUAL "android")
    add_library(library_font_bdf STATIC Bdf.cpp Bdf.h)
    target_link_libraries(library_font_bdf PUBLIC library_font PRIVATE freetype)
    target_check_style(library_font_bdf)
endif()

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_FONT_SOURCES
            Tests/Font_ut.cpp
            Tests/FontBuilder_ut.cpp
            Tests/FontSheet_ut.cpp
            Tests/GlyphImages.h
            Tests/Shadow_ut.cpp)

    add_library(test_library_font OBJECT ${TEST_LIBRARY_FONT_SOURCES})
    target_link_libraries(test_library_font PUBLIC testing_unit library_font)

    target_check_style(test_library_font)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_font)

    if(OE_BUILD_TOOLS AND NOT OE_BUILD_PLATFORM STREQUAL "android")
        add_library(test_library_font_bdf OBJECT Tests/Bdf_ut.cpp)
        target_link_libraries(test_library_font_bdf PUBLIC testing_unit library_font_bdf)
        target_check_style(test_library_font_bdf)
        target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_font_bdf)
    endif()
endif()
