set(OE_LICENSES_DIR ${PROJECT_BINARY_DIR}/licenses) # License files, one folder per library. Embedded into library_licenses.

# Adds license files of a library to what --license prints.
function(add_license LIBRARY_NAME) # ARGN is the license files.
    file(COPY ${ARGN} DESTINATION ${OE_LICENSES_DIR}/${LIBRARY_NAME})
endfunction()
