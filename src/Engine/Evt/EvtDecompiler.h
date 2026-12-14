#pragma once

#include <string>

#include "Engine/Evt/EvtEnums.h"

class EvtProgram;

/**
 * Turns an evt file into a Lua script for MMExtension's `evt` API that does what the file does. The script holds all
 * of the file's events, and is meant to be run in place of the file, not next to it.
 *
 * An event turns into a function for each way of entering it that does something. Running the event by its id is one
 * way. Each timer and each map trigger in an event of a map is another, and so is the check whether a topic is offered
 * in an event of `global.evt`. The function for running an event by its id is there even if it does nothing, unless
 * the event is one of a map and all that it has is a hint.
 *
 * @param program                       The evt file.
 * @param source                        Which evt file it is.
 * @return                              The script.
 */
std::string decompileEvt(const EvtProgram &program, EvtSource source);
