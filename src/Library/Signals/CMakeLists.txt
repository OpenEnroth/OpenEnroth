cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_SIGNALS_SOURCES
        DeferredCalls.cpp
        SignalEndpoint.cpp)

set(LIBRARY_SIGNALS_HEADERS
        DeferredCalls.h
        SignalEndpoint.h
        Signal.h)

add_library(library_signals STATIC ${LIBRARY_SIGNALS_SOURCES} ${LIBRARY_SIGNALS_HEADERS})
target_link_libraries(library_signals PUBLIC utility)
target_check_style(library_signals)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_SIGNALS_SOURCES
            Tests/DeferredCalls_ut.cpp
            Tests/Signal_ut.cpp)

    add_library(test_library_signals OBJECT ${TEST_LIBRARY_SIGNALS_SOURCES})
    target_link_libraries(test_library_signals PUBLIC testing_unit library_signals)

    target_check_style(test_library_signals)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_signals)
endif()
