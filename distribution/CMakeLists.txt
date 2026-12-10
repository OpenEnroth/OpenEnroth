cmake_minimum_required(VERSION 3.24 FATAL_ERROR)

if(WIN32)
    add_custom_target(OpenEnroth_Package
            ${CMAKE_COMMAND} -E copy ${PROJECT_SOURCE_DIR}/LICENSE LICENSE.txt
            COMMAND ${CMAKE_COMMAND} -E copy ${PROJECT_BINARY_DIR}/NOTICE NOTICE.txt
            COMMAND ${CMAKE_COMMAND} -E tar cf ${CMAKE_CURRENT_BINARY_DIR}/OpenEnroth.zip --format=zip $<TARGET_FILE_NAME:OpenEnroth> LICENSE.txt NOTICE.txt
                $<$<CONFIG:Debug,RelWithDebInfo>:$<TARGET_PDB_FILE_NAME:OpenEnroth>> # Only these configurations link with /debug.
            DEPENDS OpenEnroth
            WORKING_DIRECTORY $<TARGET_FILE_DIR:OpenEnroth>
            VERBATIM
            COMMAND_EXPAND_LISTS)
elseif(APPLE)
    add_custom_target(OpenEnroth_Package
            ${CMAKE_CURRENT_SOURCE_DIR}/macos/make_dmg.sh $<TARGET_BUNDLE_DIR:OpenEnroth> $<TARGET_BUNDLE_CONTENT_DIR:OpenEnroth>/Resources/OpenEnroth.icns
                ${CMAKE_CURRENT_SOURCE_DIR}/macos/background.jpg ${CMAKE_CURRENT_BINARY_DIR}/OpenEnroth.dmg
            DEPENDS OpenEnroth
            VERBATIM)
elseif(OE_BUILD_PLATFORM STREQUAL "android")
    if(NOT OE_ANDROID_LICENSE_ASSETS_DIR)
        message(FATAL_ERROR "OE_ANDROID_LICENSE_ASSETS_DIR is not set, the Gradle build passes it.")
    endif()
    add_custom_target(OpenEnroth_AndroidLicenseAssets
            ${CMAKE_COMMAND} -E make_directory ${OE_ANDROID_LICENSE_ASSETS_DIR}
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_BINARY_DIR}/NOTICE ${OE_ANDROID_LICENSE_ASSETS_DIR}
            VERBATIM)
    add_dependencies(main OpenEnroth_AndroidLicenseAssets) # Gradle builds only main, and packs the assets after that.
endif()
