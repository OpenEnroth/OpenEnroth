cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_LAYOUT_SOURCES
        CanvasLayout.cpp
        GridLayout.cpp
        LayoutBox.cpp
        LayoutTrack.cpp
        LeafBox.cpp
        LinearLayout.cpp)

set(LIBRARY_LAYOUT_HEADERS
        CanvasLayout.h
        GridLayout.h
        LayoutBox.h
        LayoutTrack.h
        LeafBox.h
        LinearLayout.h)

add_library(library_layout STATIC ${LIBRARY_LAYOUT_SOURCES} ${LIBRARY_LAYOUT_HEADERS})
target_link_libraries(library_layout PUBLIC library_geometry utility)
target_check_style(library_layout)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_LAYOUT_SOURCES
            Tests/CanvasLayout_ut.cpp
            Tests/GridLayout_ut.cpp
            Tests/LayoutBox_ut.cpp
            Tests/LayoutTrack_ut.cpp
            Tests/LeafBox_ut.cpp
            Tests/LinearLayout_ut.cpp)

    add_library(test_library_layout OBJECT ${TEST_LIBRARY_LAYOUT_SOURCES})
    target_link_libraries(test_library_layout PUBLIC testing_unit library_layout)

    target_check_style(test_library_layout)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_layout)
endif()
