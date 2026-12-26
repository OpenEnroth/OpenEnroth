cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(PLATFORM_SDL_SOURCES
        SdlEnumTranslation.cpp
        SdlEventLoop.cpp
        SdlGamepad.cpp
        SdlLogSource.cpp
        SdlOpenGLContext.cpp
        SdlPlatform.cpp
        SdlPlatformSharedState.cpp
        SdlWindow.cpp)

set(PLATFORM_SDL_HEADERS
        SdlEnumTranslation.h
        SdlEventLoop.h
        SdlGamepad.h
        SdlLogSource.h
        SdlOpenGLContext.h
        SdlPlatform.h
        SdlPlatformSharedState.h
        SdlWindow.h
        SdlFreeDeleter.h)

set(PLATFORM_SDL_MAIN_SOURCES
        SdlMain.cpp)

set(PLATFORM_SDL_MAIN_HEADERS)

# Need to have main in an OBJECT lib so that it's properly exported from Android .so.
add_library(library_platform_main OBJECT ${PLATFORM_SDL_MAIN_SOURCES} ${PLATFORM_SDL_MAIN_HEADERS})
target_check_style(library_platform_main)
target_link_libraries(library_platform_main PRIVATE SDL3::SDL3OE)

add_library(library_platform_sdl STATIC ${PLATFORM_SDL_SOURCES} ${PLATFORM_SDL_HEADERS})
target_check_style(library_platform_sdl)
target_link_libraries(library_platform_sdl PUBLIC utility library_logger PRIVATE SDL3::SDL3OE)

# Currently we have only one implementation library defining Platform::createStandardPlatform function, but we used
# to have two. So we're keeping the old mechanism with an additional library_platform_implementation library.
add_library(library_platform_implementation INTERFACE)
target_link_libraries(library_platform_implementation INTERFACE library_platform_sdl)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_PLATFORM_SDL_SOURCES
            Tests/SdlEventLoop_ut.cpp)

    add_library(test_library_platform_sdl OBJECT ${TEST_LIBRARY_PLATFORM_SDL_SOURCES})
    target_link_libraries(test_library_platform_sdl PUBLIC testing_unit library_platform_sdl library_platform_interface SDL3::SDL3OE)

    target_check_style(test_library_platform_sdl)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_platform_sdl)
endif()
