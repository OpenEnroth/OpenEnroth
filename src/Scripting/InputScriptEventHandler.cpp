#include "InputScriptEventHandler.h"

#include <sol/sol.hpp>

#include "GlobalFunctions.h"

InputScriptEventHandler::InputScriptEventHandler(sol::state_view solState) : PlatformEventFilter({ EVENT_KEY_PRESS }), _solState(solState) {}

bool InputScriptEventHandler::keyPressEvent(const PlatformKeyEvent *event) {
    sol::protected_function function = findGlobalFunction(_solState, "_globalOnKeyPress");
    if (!function.valid())
        return false;

    sol::protected_function errorHandler = findGlobalFunction(_solState, "_globalErrorHandler");
    if (errorHandler.valid())
        function.set_error_handler(errorHandler);

    sol::protected_function_result result = function(event->key);
    return result.valid() && lua_toboolean(result.lua_state(), result.stack_index());
}
