#include "GlobalFunctions.h"

sol::protected_function findGlobalFunction(sol::state_view solState, std::string_view name) {
    // `raw_get` doesn't run the metamethods of `_G`, and for an `optional` sol2 doesn't raise an error on a wrong type.
    return solState.globals().raw_get<sol::optional<sol::protected_function>>(name).value_or(sol::protected_function());
}
