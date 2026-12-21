# Registers third-party software for the license texts that `OpenEnroth --license` prints. Call it from
# thirdparty/CMakeLists.txt, which runs before write_notice.
#
# NAME and URL head the software's entry, URL being where its source lives. The remaining arguments are the files
# holding its license texts, relative to DIR, and each text is headed with its path as given, or with its file name
# when that path is absolute. A relative DIR resolves against the calling directory.
function(add_notice NAME URL DIR)
    cmake_path(ABSOLUTE_PATH DIR BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
    set(FILES)
    set(LABELS)
    foreach(FILE IN LISTS ARGN)
        if(IS_ABSOLUTE "${FILE}")
            cmake_path(GET FILE FILENAME LABEL)
        else()
            set(LABEL "${FILE}")
        endif()
        cmake_path(ABSOLUTE_PATH FILE BASE_DIRECTORY "${DIR}" NORMALIZE)
        if(NOT EXISTS "${FILE}")
            message(FATAL_ERROR "License file '${FILE}' of '${NAME}' doesn't exist.")
        endif()
        list(APPEND FILES "${FILE}")
        list(APPEND LABELS "${LABEL}")
    endforeach()

    set_property(GLOBAL APPEND PROPERTY OE_NOTICE_NAMES "${NAME}")
    set_property(GLOBAL PROPERTY "OE_NOTICE_URL_${NAME}" "${URL}")
    set_property(GLOBAL PROPERTY "OE_NOTICE_FILES_${NAME}" "${FILES}")
    set_property(GLOBAL PROPERTY "OE_NOTICE_LABELS_${NAME}" "${LABELS}")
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
        list(APPEND URLS "${URL}")
    endforeach()

    file(STRINGS "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../.gitmodules" LINES)
    foreach(LINE IN LISTS LINES)
        if(LINE MATCHES "^[ \t]*path = thirdparty/([^ \t]+)")
            set(SUBMODULE "${CMAKE_MATCH_1}")
        elseif(LINE MATCHES "^[ \t]*url = ([^ \t]+)")
            string(REGEX REPLACE "\\.git$" "" URL "${CMAKE_MATCH_1}")
            if(NOT SUBMODULE IN_LIST ARGN AND NOT URL IN_LIST URLS)
                message(FATAL_ERROR "Submodule thirdparty/${SUBMODULE} has no notice. Call add_notice for ${URL}, or pass "
                                    "the submodule to check_submodule_notices if nothing of it ships or its license asks for no notice.")
            endif()
        endif()
    endforeach()
endfunction()

function(append_notice_entry OUTPUT NAME URL FILES LABELS)
    string(REPEAT "*" 80 RULE) # No license text has a line like this.
    file(APPEND "${OUTPUT}" "${RULE}\n${NAME}\n${URL}\n${RULE}\n")
    foreach(FILE LABEL IN ZIP_LISTS FILES LABELS)
        file(READ "${FILE}" TEXT)
        string(REPLACE "\r" "" TEXT "${TEXT}") # Some libraries commit license files with CRLF, and Git on Windows can check out others with CRLF.
        string(REGEX REPLACE "^\n+|\n+$" "" TEXT "${TEXT}")
        file(APPEND "${OUTPUT}" "\n---- ${LABEL} ----\n\n${TEXT}\n")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FILE}")
    endforeach()
    file(APPEND "${OUTPUT}" "\n")
endfunction()

# Writes the license texts that `OpenEnroth --license` prints: OpenEnroth's own, then those of all registered
# third-party software, then those of the prebuilt dependencies when the build uses them.
#
# OUTPUT is the path of the file to write.
function(write_notice OUTPUT)
    file(WRITE "${OUTPUT}" "")
    append_notice_entry("${OUTPUT}" OpenEnroth https://github.com/OpenEnroth/OpenEnroth
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../LICENSE" LICENSE)
    file(APPEND "${OUTPUT}"
        "OpenEnroth includes the third-party software listed below, each entry followed by its license texts.\n"
        "\n"
        "To use a modified version of a library under the GNU LGPL, rebuild OpenEnroth against it from the source at\n"
        "https://github.com/OpenEnroth/OpenEnroth. Every entry below links to the source of its software.\n"
        "\n")

    get_property(NAMES GLOBAL PROPERTY OE_NOTICE_NAMES)
    foreach(NAME IN LISTS NAMES)
        get_property(URL GLOBAL PROPERTY "OE_NOTICE_URL_${NAME}")
        get_property(FILES GLOBAL PROPERTY "OE_NOTICE_FILES_${NAME}")
        get_property(LABELS GLOBAL PROPERTY "OE_NOTICE_LABELS_${NAME}")
        append_notice_entry("${OUTPUT}" "${NAME}" "${URL}" "${FILES}" "${LABELS}")
    endforeach()

    if(OE_USE_PREBUILT_DEPENDENCIES)
        set(LICENSES_DIR "${PREBUILT_DEPS_DIR}/share/licenses")
        if(NOT IS_DIRECTORY "${LICENSES_DIR}")
            message(FATAL_ERROR "Prebuilt dependencies '${PREBUILT_DEPS_TAG}' carry no license texts in '${LICENSES_DIR}'.")
        endif()

        file(GLOB LIBRARIES RELATIVE "${LICENSES_DIR}" "${LICENSES_DIR}/*")
        foreach(LIBRARY IN LISTS LIBRARIES)
            file(GLOB_RECURSE LABELS RELATIVE "${LICENSES_DIR}/${LIBRARY}" "${LICENSES_DIR}/${LIBRARY}/*")
            list(TRANSFORM LABELS PREPEND "${LICENSES_DIR}/${LIBRARY}/" OUTPUT_VARIABLE FILES)
            append_notice_entry("${OUTPUT}" "${LIBRARY}"
                "https://github.com/OpenEnroth/OpenEnroth_Dependencies/tree/${PREBUILT_DEPS_TAG}" "${FILES}" "${LABELS}")
        endforeach()
    endif()
endfunction()
