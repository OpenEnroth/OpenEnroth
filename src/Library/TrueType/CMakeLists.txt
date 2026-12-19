cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_TRUETYPE_SOURCES
        FreeTypeFace.cpp
        Mm7Typefaces.cpp
        TrueTypeFontSettings.cpp
        TrueTypeRender.cpp)

set(LIBRARY_TRUETYPE_HEADERS
        FreeTypeFace.h
        Mm7Typefaces.h
        TrueTypeFontSettings.h
        TrueTypeRender.h)

add_library(library_truetype STATIC ${LIBRARY_TRUETYPE_SOURCES} ${LIBRARY_TRUETYPE_HEADERS})
target_link_libraries(library_truetype PUBLIC library_image library_lod_formats utility PRIVATE freetype)
target_check_style(library_truetype)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_TRUETYPE_SOURCES
            Tests/FreeTypeFace_ut.cpp
            Tests/Mm7Typefaces_ut.cpp
            Tests/TrueTypeFontSettings_ut.cpp)

    add_library(test_library_truetype OBJECT ${TEST_LIBRARY_TRUETYPE_SOURCES})
    target_link_libraries(test_library_truetype PUBLIC testing_unit library_truetype)

    target_check_style(test_library_truetype)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_truetype)
endif()
