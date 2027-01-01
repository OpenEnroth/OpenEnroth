#pragma once

#include "Library/Cli/CliApp.h"

/**
 * Adds a `-h,--help` flag for test binaries, which prints the help of the app and then Google Test's own, and makes
 * `CliApp::parse` request an exit.
 *
 * @param app                           App to add the flag to.
 * @return                              The added flag.
 */
CLI::Option *addGoogleTestHelpFlag(CliApp *app);
