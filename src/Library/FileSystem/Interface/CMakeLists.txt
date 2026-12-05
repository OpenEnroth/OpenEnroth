cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_FILESYSTEM_INTERFACE_SOURCES
        FileSystem.cpp
        FileSystemException.cpp
        NormalPath.cpp
        NormalPathView.cpp
        ReadOnlyFileSystem.cpp)

set(LIBRARY_FILESYSTEM_INTERFACE_HEADERS
        FileSystem.h
        FileSystemEnums.h
        FileSystemException.h
        NormalPath.h
        NormalPathView.h
        ReadOnlyFileSystem.h
        FileSystemFwd.h)

add_library(library_filesystem_interface STATIC ${LIBRARY_FILESYSTEM_INTERFACE_SOURCES} ${LIBRARY_FILESYSTEM_INTERFACE_HEADERS})
target_link_libraries(library_filesystem_interface PUBLIC utility)
target_check_style(library_filesystem_interface)

if(OE_BUILD_TESTS)
    set(TEST_LIBRARY_FILESYSTEM_INTERFACE_SOURCES
            Tests/FileSystem_ut.cpp
            Tests/NormalPath_ut.cpp)

    add_library(test_library_filesystem_interface OBJECT ${TEST_LIBRARY_FILESYSTEM_INTERFACE_SOURCES})
    target_link_libraries(test_library_filesystem_interface PUBLIC testing_unit library_filesystem_interface library_filesystem_memory library_filesystem_sub)

    target_check_style(test_library_filesystem_interface)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_library_filesystem_interface)
endif()
