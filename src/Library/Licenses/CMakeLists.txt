cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_LICENSES_SOURCES
        Licenses.cpp)

set(LIBRARY_LICENSES_HEADERS
        Licenses.h)

add_library(library_licenses STATIC ${LIBRARY_LICENSES_SOURCES} ${LIBRARY_LICENSES_HEADERS})
target_link_libraries(library_licenses PRIVATE library_filesystem_embedded resources utility)
target_check_style(library_licenses)
