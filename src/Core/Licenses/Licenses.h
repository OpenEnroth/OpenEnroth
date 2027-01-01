#pragma once

#include "Library/Cli/CliApp.h"

/**
 * Adds a `--license` flag, which prints the licenses of OpenEnroth and of the third-party software it includes, and
 * exits the process.
 *
 * @param app                           App to add the flag to.
 * @return                              The added flag.
 */
CLI::Option *addLicenseFlag(CliApp *app);
