cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(CORE_TIME_SOURCES
        Duration.cpp)

set(CORE_TIME_HEADERS
        Duration.h
        Time.h)

add_library(core_time STATIC ${CORE_TIME_SOURCES} ${CORE_TIME_HEADERS})
target_check_style(core_time)
target_link_libraries(core_time PUBLIC
        library_random)

if(OE_BUILD_TESTS)
    set(TEST_CORE_TIME_SOURCES
            Tests/Duration_ut.cpp
            Tests/Time_ut.cpp)

    add_library(test_core_time OBJECT ${TEST_CORE_TIME_SOURCES})
    target_link_libraries(test_core_time PUBLIC testing_unit core_time)

    target_check_style(test_core_time)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_core_time)
endif()
