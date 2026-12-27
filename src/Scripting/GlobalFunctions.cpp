#include "GlobalFunctions.h"

sol::protected_function findGlobalFunction(sol::state_view solState, std::string_view name) {
    sol::object global = solState.globals().raw_get<sol::object>(name);
    if (global.get_type() != sol::type::function)
        return {};
    return global.as<sol::protected_function>();
}
