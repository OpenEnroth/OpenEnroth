#pragma once

#include <string>

/**
 * @return                              Whether the build added any license files, see `add_license` in CMake.
 */
bool hasLicenses();

/**
 * @return                              License texts of OpenEnroth and of the third-party software it includes, with a
 *                                      header for each library.
 */
std::string licenseTexts();
