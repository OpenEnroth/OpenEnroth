cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_PIXEL_ART_SOURCES
        Chains.cpp
        DouglasPeucker.cpp
        Field.cpp
        Fitting.cpp
        LineFits.cpp
        Masks.cpp
        Mirror.cpp
        Raster.cpp
        Slopes.cpp
        Thinning.cpp
        Tracing.cpp)

set(LIBRARY_PIXEL_ART_HEADERS
        Chains.h
        DouglasPeucker.h
        Field.h
        Fitting.h
        LineFits.h
        Masks.h
        Mirror.h
        PixelMath.h
        Raster.h
        Slopes.h
        Thinning.h
        Tracing.h)

add_library(library_pixel_art STATIC ${LIBRARY_PIXEL_ART_SOURCES} ${LIBRARY_PIXEL_ART_HEADERS})
target_link_libraries(library_pixel_art PUBLIC library_image library_geometry utility)
target_check_style(library_pixel_art)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_PIXEL_ART_SOURCES
            Tests/Chains_ut.cpp
            Tests/DouglasPeucker_ut.cpp
            Tests/Field_ut.cpp
            Tests/Fitting_ut.cpp
            Tests/LineFits_ut.cpp
            Tests/Masks_ut.cpp
            Tests/Mirror_ut.cpp
            Tests/PixelMath_ut.cpp
            Tests/Raster_ut.cpp
            Tests/Slopes_ut.cpp
            Tests/Thinning_ut.cpp
            Tests/Tracing_ut.cpp)

    add_library(test_library_pixel_art OBJECT ${TEST_LIBRARY_PIXEL_ART_SOURCES})
    target_link_libraries(test_library_pixel_art PUBLIC testing_unit library_pixel_art)

    target_check_style(test_library_pixel_art)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_pixel_art)
endif()
