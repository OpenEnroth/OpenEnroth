#pragma once

#include <string_view>

#include <sol/sol.hpp>

/**
 * Finds a global function that scripts define for C++ to call, e.g. `_globalOnKeyPress`. Unlike `solState[name]`, this
 * doesn't run the metamethods of `_G` and doesn't raise a Lua error if the global isn't a function, so it can be used
 * outside of a `pcall`.
 *
 * @param solState                      Lua state to look in.
 * @param name                          Name of the global.
 * @return                              The function, invalid if `_G` itself has no function with this name.
 */
[[nodiscard]] sol::protected_function findGlobalFunction(sol::state_view solState, std::string_view name);
