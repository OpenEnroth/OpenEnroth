cmake_minimum_required(VERSION 3.24 FATAL_ERROR)

set(BUILD_TESTING OFF CACHE BOOL "Don't build tests for subprojects. Value is forced." FORCE)

# Allow overriding options in subprojects by setting a normal variable of the same name.
# Note that setting a CMAKE_POLICY_* variable is the intended way to pass this policy to a subproject.
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)

include(FetchContent)

# Using EXCLUDE_FROM_ALL when adding subdirectories so that we dont add the libs to install target.
add_subdirectory(cmrc EXCLUDE_FROM_ALL)
file(COPY cmrc/LICENSE.txt DESTINATION ${OE_LICENSES_DIR}/cmrc)
add_subdirectory(fast_float EXCLUDE_FROM_ALL)
file(COPY fast_float/LICENSE-MIT DESTINATION ${OE_LICENSES_DIR}/fast_float)
add_subdirectory(glm EXCLUDE_FROM_ALL)
file(COPY glm/copying.txt DESTINATION ${OE_LICENSES_DIR}/glm)
add_subdirectory(magic_enum EXCLUDE_FROM_ALL)
file(COPY magic_enum/LICENSE DESTINATION ${OE_LICENSES_DIR}/magic_enum)
add_subdirectory(cli11 EXCLUDE_FROM_ALL)
file(COPY cli11/LICENSE DESTINATION ${OE_LICENSES_DIR}/cli11)
add_subdirectory(nlohmann_json EXCLUDE_FROM_ALL)
file(COPY nlohmann_json/LICENSE.MIT DESTINATION ${OE_LICENSES_DIR}/nlohmann_json)
add_subdirectory(imgui EXCLUDE_FROM_ALL)
file(COPY imgui/imgui/LICENSE.txt DESTINATION ${OE_LICENSES_DIR}/imgui)

# sol2
add_subdirectory(sol2 EXCLUDE_FROM_ALL)
file(COPY sol2/LICENSE.txt DESTINATION ${OE_LICENSES_DIR}/sol2)
target_compile_definitions(sol2 INTERFACE SOL_EXCEPTIONS_ALWAYS_UNSAFE=1) # Make sure sol2 doesn't propagate C++ exceptions to luajit.
target_compile_definitions(sol2 INTERFACE SOL_ALL_SAFETIES_ON=1) # Check types and catch errors in calls to Lua in every build, by default only Debug does.

# fmt
add_subdirectory(fmt EXCLUDE_FROM_ALL)
file(COPY fmt/LICENSE DESTINATION ${OE_LICENSES_DIR}/fmt)
target_compile_definitions(fmt INTERFACE FMT_USE_NONTYPE_TEMPLATE_ARGS) # Enable _cf literals.

# glad
add_subdirectory(glad EXCLUDE_FROM_ALL)
file(DOWNLOAD https://raw.githubusercontent.com/Dav1dde/glad/v2.0.2/LICENSE ${OE_LICENSES_DIR}/glad/LICENSE
    EXPECTED_HASH SHA256=cbb325cd4ac5bd06717ffa34a322b984f9d285e4c67c8ca1b7380d6ef08c2a77 TIMEOUT 60) # glad/ holds only what glad 2.0.2 generated.
file(DOWNLOAD https://raw.githubusercontent.com/apache/www-site/01b1be9fbc5cd93b6794f5653a58b9b863807f84/content/licenses/LICENSE-2.0.txt ${OE_LICENSES_DIR}/glad/LICENSE-2.0.txt
    EXPECTED_HASH SHA256=cfc7749b96f63bd31c3c42b5c471bf756814053e847c10f3eb003417bc523d30 TIMEOUT 60) # glad's LICENSE only links to it.
target_include_directories(glad INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/glad/include)

# luajit
set(LUAJIT_DIR ${CMAKE_CURRENT_LIST_DIR}/luajit)
if(CMAKE_CROSSCOMPILING AND CMAKE_SIZEOF_VOID_P EQUAL 4 AND CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "aarch64")
    # luajit-cmake builds buildvm with -m32 for a 32-bit target, and gcc on arm64 has no -m32. The i686 cross compiler
    # builds it instead, linked statically so that i386 emulation can run it without i386 libraries.
    find_program(OE_LUAJIT_BUILDVM_C_COMPILER i686-linux-gnu-gcc NO_CMAKE_FIND_ROOT_PATH)
    if(NOT OE_LUAJIT_BUILDVM_C_COMPILER)
        message(FATAL_ERROR "Building for a 32-bit target on arm64 Linux needs i686-linux-gnu-gcc for luajit's buildvm. On Ubuntu, install gcc-i686-linux-gnu and libc6-dev-i386-cross.")
    endif()
    set(LUAJIT_BUILDVM_CMAKE_ARGS -DCMAKE_C_COMPILER=${OE_LUAJIT_BUILDVM_C_COMPILER} -DCMAKE_EXE_LINKER_FLAGS=-static)
endif()
include(${CMAKE_CURRENT_LIST_DIR}/luajit-cmake/LuaJIT.cmake)
target_include_directories(libluajit INTERFACE ${CMAKE_CURRENT_BINARY_DIR})
file(COPY luajit/COPYRIGHT DESTINATION ${OE_LICENSES_DIR}/luajit)
if(OE_USE_SANITIZERS)
    target_compile_options(libluajit PRIVATE -fno-sanitize=undefined) # Luajit's runtime trips UBSan on every Lua load.
endif()
if(OE_USE_SANITIZERS AND NOT CMAKE_CROSSCOMPILING) # A cross build makes the host tools in a separate project that never sees these flags.
    foreach(TOOL minilua buildvm) # Luajit runs these during the build, and they leak by design.
        target_compile_options(${TOOL} PRIVATE -fno-sanitize=all)
        target_link_options(${TOOL} PRIVATE -fno-sanitize=all)
    endforeach()
endif()
if(TARGET check_tidy)
    add_dependencies(check_tidy libluajit) # Scripting sources include the luajit.h that's generated here.
endif()

# inifile_cpp, would rather not use add_subdirectory
add_library(inicpp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/inifile_cpp/include/inicpp.h)
target_include_directories(inicpp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/inifile_cpp/include)
file(COPY inifile_cpp/LICENSE.txt DESTINATION ${OE_LICENSES_DIR}/inifile_cpp)
add_library(inicpp::inicpp ALIAS inicpp)

# tcpp (header-only C preprocessor)
add_library(tcpp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/tcpp/source/tcppLibrary.hpp)
target_include_directories(tcpp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/tcpp/source)
add_library(tcpp::tcpp ALIAS tcpp)
file(COPY tcpp/LICENSE DESTINATION ${OE_LICENSES_DIR}/tcpp)

# subprocess.h
add_library(subprocess INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/subprocess/subprocess.h)
target_include_directories(subprocess INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/subprocess)
add_library(subprocess::subprocess ALIAS subprocess)
file(COPY subprocess/LICENSE DESTINATION ${OE_LICENSES_DIR}/subprocess)

# small_vector
add_subdirectory(small_vector EXCLUDE_FROM_ALL)
file(COPY small_vector/LICENSE DESTINATION ${OE_LICENSES_DIR}/small_vector)

# spdlog
set(SPDLOG_FMT_EXTERNAL ON)
set(SPDLOG_DISABLE_DEFAULT_LOGGER ON)
if(OE_BUILD_PLATFORM STREQUAL "windows")
    set(SPDLOG_WCHAR_SUPPORT ON) # Use unicode APIs on Windows.
endif()
add_subdirectory(spdlog EXCLUDE_FROM_ALL)
file(COPY spdlog/LICENSE DESTINATION ${OE_LICENSES_DIR}/spdlog)

# googletest
if(OE_BUILD_TESTS)
    set(INSTALL_GTEST OFF)
    set(BUILD_GMOCK ON)
    add_subdirectory(googletest EXCLUDE_FROM_ALL)
endif()

# cpptrace, it clones libdwarf with FetchContent at configure time. The options below are libdwarf's and
# cpptrace's, and they only take effect thanks to the CMP0077 default set at the top of this file.
if(NOT OE_BUILD_PLATFORM STREQUAL "android")
    # Cpptrace picks execinfo on macos, which starts traces two frames in - a trace taken inside
    # stackTraceToString opens at its caller's caller, and FunctionNamesAreResolved fails exactly that way.
    # The built-in unwinder is what the C++ runtime unwinds with - libgcc on linux, the system libunwind on
    # macos - and it's already linked. Windows is left alone because it wants dbghelp.
    if(NOT OE_BUILD_PLATFORM STREQUAL "windows")
        set(CPPTRACE_UNWIND_WITH_UNWIND ON)
    endif()
    # Ubuntu's libc6-dbg installs separate debug files with compressed sections, and libdwarf reads them only when
    # built with both zlib and zstd.
    set(ENABLE_DECOMPRESSION ON) # Libdwarf links our own ZLIB::ZLIB, and looks for a zlib of its own only when that target doesn't exist.
    set(CPPTRACE_USE_EXTERNAL_ZSTD OFF) # Cpptrace downloads zstd at configure time.
    set(CPPTRACE_DISABLE_CXX_20_MODULES ON) # Nothing imports cpptrace, and module scanning needs a ninja generator.
    add_subdirectory(cpptrace EXCLUDE_FROM_ALL)
    file(COPY cpptrace/LICENSE DESTINATION ${OE_LICENSES_DIR}/cpptrace)
    FetchContent_GetProperties(libdwarf)
    if(libdwarf_POPULATED) # Cpptrace symbolizes with dbghelp on Windows, and can use a system libdwarf or addr2line elsewhere.
        set(LIBDWARF_DIR ${libdwarf_SOURCE_DIR}/src/lib/libdwarf)
        file(COPY ${LIBDWARF_DIR}/COPYING ${LIBDWARF_DIR}/LIBDWARFCOPYRIGHT ${LIBDWARF_DIR}/LGPL.txt DESTINATION ${OE_LICENSES_DIR}/libdwarf)
        FetchContent_GetProperties(zstd)
        file(COPY ${zstd_SOURCE_DIR}/LICENSE DESTINATION ${OE_LICENSES_DIR}/zstd)
    endif()
endif()

# generator
set(GENERATOR_BUILD_PACKAGE OFF)
set(GENERATOR_BUILD_TESTS OFF)
add_subdirectory(generator EXCLUDE_FROM_ALL)
file(COPY generator/COPYING DESTINATION ${OE_LICENSES_DIR}/generator)

# lambda2
add_subdirectory(lambda2) # The Boost license asks for no notice in compiled code.

# ztd.text
set(ZTD_IDK_EXCLUDE_FROM_ALL ON)
add_subdirectory(ztd_text EXCLUDE_FROM_ALL)
file(COPY ztd_text/LICENSE.md ztd_text/NOTICE DESTINATION ${OE_LICENSES_DIR}/ztd.text)
foreach(LIBRARY ztd.idk ztd.inline_containers ztd.encoding_tables ztd.cuneicode ztd.platform)
    FetchContent_GetProperties(${LIBRARY})
    file(COPY ${${LIBRARY}_SOURCE_DIR}/LICENSE.md DESTINATION ${OE_LICENSES_DIR}/${LIBRARY})
endforeach()
file(COPY ${ztd.cuneicode_SOURCE_DIR}/NOTICE DESTINATION ${OE_LICENSES_DIR}/ztd.cuneicode)
