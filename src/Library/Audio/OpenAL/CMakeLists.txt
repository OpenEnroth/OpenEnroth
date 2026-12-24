cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_AUDIO_OPENAL_SOURCES
        OpenALBuffer.cpp
        OpenALContext.cpp
        OpenALDeleters.cpp
        OpenALEnumTranslation.cpp
        OpenALErrors.cpp
        OpenALSharedState.cpp
        OpenALSource.cpp)

set(LIBRARY_AUDIO_OPENAL_HEADERS
        OpenALBuffer.h
        OpenALContext.h
        OpenALDeleters.h
        OpenALEnumTranslation.h
        OpenALErrors.h
        OpenALSharedState.h
        OpenALSource.h)

add_library(library_audio_openal STATIC ${LIBRARY_AUDIO_OPENAL_SOURCES} ${LIBRARY_AUDIO_OPENAL_HEADERS})
target_check_style(library_audio_openal)
target_link_libraries(library_audio_openal PUBLIC library_audio_interface library_logger PRIVATE OpenAL::OpenAL)

add_library(library_audio_implementation INTERFACE)
target_link_libraries(library_audio_implementation INTERFACE library_audio_openal)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_AUDIO_OPENAL_SOURCES
            Tests/OpenALContext_ut.cpp)

    set(TEST_LIBRARY_AUDIO_OPENAL_HEADERS
            Tests/OpenALLoopback.h)

    add_library(test_library_audio_openal OBJECT ${TEST_LIBRARY_AUDIO_OPENAL_SOURCES} ${TEST_LIBRARY_AUDIO_OPENAL_HEADERS})
    target_link_libraries(test_library_audio_openal PUBLIC testing_unit library_audio_openal OpenAL::OpenAL)

    target_check_style(test_library_audio_openal)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_audio_openal)
endif()
