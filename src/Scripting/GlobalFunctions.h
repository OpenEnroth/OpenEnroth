#pragma once

#include <string_view>

#include <sol/sol.hpp>

/**
 * Finds a global function that scripts define for C++ to call, e.g. `_globalOnKeyPress`. Never raises a Lua error, so
 * it's safe to call outside of a `pcall`.
 *
 * @param solState                      Lua state to look in.
 * @param name                          Name of the global.
 * @return                              The function, invalid if there's no such global or if it isn't a function.
 */
[[nodiscard]] sol::protected_function findGlobalFunction(sol::state_view solState, std::string_view name);
