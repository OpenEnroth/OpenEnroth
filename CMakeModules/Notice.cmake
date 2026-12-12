include_guard(GLOBAL)

# Registers third-party software for the NOTICE file that ships with OpenEnroth.
#
# NAME is what NOTICE calls the software, URL is where its source lives, and the remaining arguments are the files
# holding its license texts. Relative paths are resolved against the calling directory.
function(add_notice NAME URL)
    get_property(WRITTEN GLOBAL PROPERTY OE_NOTICE_WRITTEN)
    if(WRITTEN)
        message(FATAL_ERROR "NOTICE is already written, register '${NAME}' in thirdparty/CMakeLists.txt.")
    endif()

    set(FILES)
    foreach(FILE IN LISTS ARGN)
        cmake_path(ABSOLUTE_PATH FILE BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
        if(NOT EXISTS "${FILE}")
            message(FATAL_ERROR "License file '${FILE}' of '${NAME}' doesn't exist.")
        endif()
        list(APPEND FILES "${FILE}")
    endforeach()

    set_property(GLOBAL APPEND PROPERTY OE_NOTICE_NAMES "${NAME}")
    set_property(GLOBAL PROPERTY "OE_NOTICE_URL_${NAME}" "${URL}")
    set_property(GLOBAL PROPERTY "OE_NOTICE_FILES_${NAME}" "${FILES}")
endfunction()

# Fails the configuration if a submodule under thirdparty has no notice registered with its URL.
#
# The arguments are the paths, relative to thirdparty, of the submodules that need no notice, either because nothing
# of theirs ships or because their license asks for none in compiled code.
function(check_submodule_notices)
    get_property(NAMES GLOBAL PROPERTY OE_NOTICE_NAMES)
    set(URLS)
    foreach(NAME IN LISTS NAMES)
        get_property(URL GLOBAL PROPERTY "OE_NOTICE_URL_${NAME}")
        string(REGEX REPLACE "\\.git$" "" URL "${URL}")
        list(APPEND URLS "${URL}")
    endforeach()

    set(GITMODULES "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../.gitmodules")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${GITMODULES}")
    file(STRINGS "${GITMODULES}" LINES REGEX "^[ \t]*(path|url) = ")
    set(SUBMODULE)
    foreach(LINE IN LISTS LINES)
        if(LINE MATCHES "^[ \t]*path = thirdparty/([^ \t]+)")
            set(SUBMODULE "${CMAKE_MATCH_1}")
        elseif(LINE MATCHES "^[ \t]*url = ([^ \t]+)" AND SUBMODULE)
            string(REGEX REPLACE "\\.git$" "" URL "${CMAKE_MATCH_1}")
            if(NOT SUBMODULE IN_LIST ARGN AND NOT URL IN_LIST URLS)
                message(FATAL_ERROR "Submodule thirdparty/${SUBMODULE} has no notice, call add_notice for ${URL}.")
            endif()
            set(SUBMODULE)
        endif()
    endforeach()
endfunction()

function(append_notice_entry OUTPUT NAME URL)
    string(REPEAT "*" 80 RULE) # No license text in NOTICE has a line like this.
    file(APPEND "${OUTPUT}" "\n${RULE}\n${NAME}\n${URL}\n${RULE}\n")
    foreach(FILE IN LISTS ARGN)
        file(READ "${FILE}" TEXT)
        string(REPLACE "\r" "" TEXT "${TEXT}") # Git on Windows checks license files out with CRLF.
        string(REGEX REPLACE "\n+$" "" TEXT "${TEXT}")
        file(APPEND "${OUTPUT}" "\n${TEXT}\n")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FILE}")
    endforeach()
endfunction()

# Writes NOTICE with the license texts of all registered third-party software, followed by those of the prebuilt
# dependencies when the build uses them.
#
# OUTPUT is the path of the file to write.
function(write_notice OUTPUT)
    file(WRITE "${OUTPUT}"
        "OpenEnroth includes the third-party software listed below, each entry followed by its license texts.\n"
        "\n"
        "To use a modified version of a library under the GNU LGPL, rebuild OpenEnroth against it from the source at\n"
        "https://github.com/OpenEnroth/OpenEnroth. Every entry below names where the source of that software is.\n")

    get_property(NAMES GLOBAL PROPERTY OE_NOTICE_NAMES)
    foreach(NAME IN LISTS NAMES)
        get_property(URL GLOBAL PROPERTY "OE_NOTICE_URL_${NAME}")
        get_property(FILES GLOBAL PROPERTY "OE_NOTICE_FILES_${NAME}")
        append_notice_entry("${OUTPUT}" "${NAME}" "${URL}" ${FILES})
    endforeach()

    if(OE_USE_PREBUILT_DEPENDENCIES)
        set(LICENSES_DIR "${PREBUILT_DEPS_DIR}/share/licenses")
        if(NOT IS_DIRECTORY "${LICENSES_DIR}")
            message(FATAL_ERROR "Prebuilt dependencies '${PREBUILT_DEPS_TAG}' carry no license texts in '${LICENSES_DIR}'.")
        endif()

        file(GLOB LIBRARIES LIST_DIRECTORIES true RELATIVE "${LICENSES_DIR}" "${LICENSES_DIR}/*")
        list(SORT LIBRARIES CASE INSENSITIVE)
        foreach(LIBRARY IN LISTS LIBRARIES)
            file(GLOB_RECURSE FILES "${LICENSES_DIR}/${LIBRARY}/*")
            list(SORT FILES)
            append_notice_entry("${OUTPUT}" "${LIBRARY}"
                "https://github.com/OpenEnroth/OpenEnroth_Dependencies/tree/${PREBUILT_DEPS_TAG}" ${FILES})
        endforeach()
    endif()

    set_property(GLOBAL PROPERTY OE_NOTICE_WRITTEN TRUE)
endfunction()
