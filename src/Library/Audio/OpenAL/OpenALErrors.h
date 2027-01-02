#pragma once

#include <alc.h> // NOLINT: not a C system header.

/**
 * Logs and clears the current OpenAL error, if there is one.
 *
 * @param functionName                  Name of the OpenAL function that was called last, for the log message.
 * @return                              Whether there was no error.
 */
bool checkOpenALError(const char *functionName);

/**
 * Same as `checkOpenALError`, but for the `alc*` functions, which keep a separate error for every device.
 *
 * @param device                        Device that was passed to the function, or `nullptr` if it takes no device or
 *                                      failed to open one.
 * @param functionName                  Name of the OpenAL function that was called last, for the log message.
 * @return                              Whether there was no error.
 */
bool checkOpenALDeviceError(ALCdevice *device, const char *functionName);
