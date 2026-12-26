cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_AUDIO_NULL_SOURCES
        NullAudioBuffer.cpp
        NullAudioContext.cpp
        NullAudioSharedState.cpp
        NullAudioSource.cpp)

set(LIBRARY_AUDIO_NULL_HEADERS
        NullAudioBuffer.h
        NullAudioContext.h
        NullAudioSharedState.h
        NullAudioSource.h)

add_library(library_audio_null STATIC ${LIBRARY_AUDIO_NULL_SOURCES} ${LIBRARY_AUDIO_NULL_HEADERS})
target_check_style(library_audio_null)
target_link_libraries(library_audio_null PUBLIC library_audio_interface)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_AUDIO_NULL_SOURCES
            Tests/NullAudioContext_ut.cpp)

    add_library(test_library_audio_null OBJECT ${TEST_LIBRARY_AUDIO_NULL_SOURCES})
    target_link_libraries(test_library_audio_null PUBLIC testing_unit library_audio_null)

    target_check_style(test_library_audio_null)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_audio_null)
endif()
