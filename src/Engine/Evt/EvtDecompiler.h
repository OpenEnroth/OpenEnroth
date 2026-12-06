#pragma once

#include <span>
#include <string>

#include "Engine/Evt/EvtEnums.h"

class EvtProgram;

/**
 * Turns an evt file into a Lua script for MMExtension's `evt` API that does what the file does. The script starts by
 * removing the file's events, so it takes their place when it's loaded as the map's script.
 *
 * An event turns into a function for each way of entering it. Running the event by its id is one way, and each timer
 * and each map trigger in it is another. An event of `global.evt` that decides whether its topic is offered gets a
 * function for that too.
 *
 * @param program                       The evt file.
 * @param source                        Which evt file it is.
 * @param strings                       Strings of the map, from its str file. Empty for `global.evt`.
 * @return                              The script.
 */
std::string decompileEvt(const EvtProgram &program, EvtSource source, std::span<const std::string> strings);
