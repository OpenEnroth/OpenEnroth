#pragma once

#include <string>
#include <vector>

#include "Utility/System/Path.h"

class Environment;

constexpr char mm6PathOverrideKey[] = "OPENENROTH_MM6_PATH";
constexpr char mm7PathOverrideKey[] = "OPENENROTH_MM7_PATH";
constexpr char mm8PathOverrideKey[] = "OPENENROTH_MM8_PATH";

std::vector<Path> resolveMm6Paths(Environment *environment);
std::vector<Path> resolveMm7Paths(Environment *environment);
std::vector<Path> resolveMm8Paths(Environment *environment);

bool validateMm7Path(PathView dataPath, std::string *missingFile);

/**
 * @param environment                   Environment to read the platform's user folder from.
 * @return                              Folder holding saves, config and the crash log. Never empty. When the
 *                                      platform has no user folder to give, this is the working directory on
 *                                      windows and a folder in it elsewhere.
 */
Path resolveMm7UserPath(Environment *environment);
