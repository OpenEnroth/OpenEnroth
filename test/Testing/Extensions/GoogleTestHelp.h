#pragma once

/**
 * Prints an empty line, then Google Test's own command line help. For test binaries that have just printed their
 * CLI11 help.
 *
 * @param app                           Name of the executable, `argv[0]`.
 */
void printGoogleTestHelp(char *app);

/**
 * Waits for the threads of this program that are still running, for up to a second each. For a `main` that is about to
 * return. Does nothing outside Windows.
 *
 * On Windows googletest starts a thread that cleans up after a test thread once that has ended, and nothing in
 * googletest waits for it. In a Debug build it crashes when it's still running while the CRT shuts down.
 */
void waitForLeftoverThreads();
