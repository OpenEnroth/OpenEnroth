cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_FILESYSTEM_LOD_SOURCES
        LodFileSystem.cpp)

set(LIBRARY_FILESYSTEM_LOD_HEADERS
        LodFileSystem.h)

add_library(library_filesystem_lod STATIC ${LIBRARY_FILESYSTEM_LOD_SOURCES} ${LIBRARY_FILESYSTEM_LOD_HEADERS})
target_link_libraries(library_filesystem_lod PUBLIC library_filesystem_interface library_lod library_vid library_snd library_logger utility)
target_check_style(library_filesystem_lod)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_FILESYSTEM_LOD_SOURCES Tests/LodFileSystem_ut.cpp)

    add_library(test_library_filesystem_lod OBJECT ${TEST_LIBRARY_FILESYSTEM_LOD_SOURCES})
    target_link_libraries(test_library_filesystem_lod PUBLIC testing_unit library_filesystem_lod)

    target_check_style(test_library_filesystem_lod)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_filesystem_lod)
endif()
