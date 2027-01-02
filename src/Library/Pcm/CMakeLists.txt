cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_PCM_SOURCES
        PcmData.cpp)

set(LIBRARY_PCM_HEADERS
        PcmData.h
        PcmEnums.h)

add_library(library_pcm STATIC ${LIBRARY_PCM_SOURCES} ${LIBRARY_PCM_HEADERS})
target_link_libraries(library_pcm PUBLIC utility)
target_check_style(library_pcm)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_PCM_SOURCES
            Tests/PcmData_ut.cpp)

    add_library(test_library_pcm OBJECT ${TEST_LIBRARY_PCM_SOURCES})
    target_link_libraries(test_library_pcm PUBLIC testing_unit library_pcm)

    target_check_style(test_library_pcm)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_pcm)
endif()
