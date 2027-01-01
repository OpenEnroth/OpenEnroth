cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(CORE_LICENSES_SOURCES
        Licenses.cpp)

set(CORE_LICENSES_HEADERS
        Licenses.h)

file(GLOB_RECURSE LICENSES ${OE_LICENSES_DIR}/*)
cmrc_add_resource_library(licenses WHENCE ${OE_LICENSES_DIR} ${LICENSES})

add_library(core_licenses STATIC ${CORE_LICENSES_SOURCES} ${CORE_LICENSES_HEADERS})
target_link_libraries(core_licenses PUBLIC library_cli PRIVATE library_filesystem_embedded licenses utility)
target_check_style(core_licenses)
