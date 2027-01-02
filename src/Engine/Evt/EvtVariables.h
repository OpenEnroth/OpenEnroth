#pragma once

#include "Engine/Evt/EvtEnums.h"

class Character;

/**
 * The compare, set, add and subtract functions index tables with the value they get, so a script value has to pass
 * this first.
 *
 * @param opcode                        Compare, set, add or subtract opcode.
 * @param var                           Variable the command works on.
 * @param value                         Value from the script.
 * @return                              Whether `value` is in range for `var` under `opcode`.
 */
[[nodiscard]] bool isEvtVariableValueValid(EvtOpcode opcode, EvtVariable var, int value);

/**
 * @offset 0x44A5CB
 */
void setEvtVariable(Character &character, EvtVariable var, signed int a3);

/**
 * @offset 0x44AFFB
 */
void addEvtVariable(Character &character, EvtVariable var, signed int val);

/**
 * @return                          False if the subtraction could not be performed, e.g. the party doesn't have
 *                                  enough gold. A script that hits this is aborted.
 * @offset 0x44B9C4
 */
[[nodiscard]] bool subtractEvtVariable(Character &character, EvtVariable VarNum, signed int pValue);

/**
 * @offset 0x449BB4
 */
bool compareEvtVariable(Character &character, EvtVariable VarNum, signed int pValue);
