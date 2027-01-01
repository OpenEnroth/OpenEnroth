#pragma once

#include <string>

#include "Library/Cli/CliApp.h"

/**
 * Adds a `-h,--help` flag for test binaries, in place of the default one. It prints the help of the app and then Google
 * Test's own, and makes `CliApp::parse` request an exit.
 *
 * @param app                           App to add the flag to.
 * @param group                         Option group to list the flag in.
 */
void addGoogleTestHelpFlag(CliApp *app, const std::string &group);
