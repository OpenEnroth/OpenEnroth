cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_LAYOUT_SOURCES
        LayoutBox.cpp
        LeafBox.cpp
        MarginsLayout.cpp
        PinnedLayout.cpp)

set(LIBRARY_LAYOUT_HEADERS
        LayoutBox.h
        LeafBox.h
        MarginsLayout.h
        PinnedLayout.h)

add_library(library_layout STATIC ${LIBRARY_LAYOUT_SOURCES} ${LIBRARY_LAYOUT_HEADERS})
target_link_libraries(library_layout PUBLIC library_geometry utility)
target_check_style(library_layout)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_LAYOUT_SOURCES
            Tests/LayoutBox_ut.cpp
            Tests/LeafBox_ut.cpp
            Tests/MarginsLayout_ut.cpp
            Tests/PinnedLayout_ut.cpp)

    add_library(test_library_layout OBJECT ${TEST_LIBRARY_LAYOUT_SOURCES})
    target_link_libraries(test_library_layout PUBLIC testing_unit library_layout)

    target_check_style(test_library_layout)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_layout)
endif()
