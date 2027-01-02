cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

add_subdirectory(Interface)
add_subdirectory(Null)
add_subdirectory(OpenAL)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_AUDIO_SOURCES
            Tests/AudioContext_ut.cpp)

    add_library(test_library_audio OBJECT ${TEST_LIBRARY_AUDIO_SOURCES})
    target_link_libraries(test_library_audio PUBLIC testing_unit library_audio_null library_audio_openal OpenAL::OpenAL)

    target_check_style(test_library_audio)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_audio)
endif()
