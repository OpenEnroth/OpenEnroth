#include "InputScriptEventHandler.h"

#include <sol/sol.hpp>

#include "Library/Logger/Logger.h"

#include "GlobalFunctions.h"
#include "ScriptingSystem.h"

InputScriptEventHandler::InputScriptEventHandler(sol::state_view solState) : PlatformEventFilter({ EVENT_KEY_PRESS }), _solState(solState) {}

bool InputScriptEventHandler::keyPressEvent(const PlatformKeyEvent *event) {
    sol::protected_function function = findGlobalFunction(_solState, "_globalOnKeyPress");
    if (function.valid()) {
        try {
            sol::protected_function errorHandler = findGlobalFunction(_solState, "_globalErrorHandler");
            if (errorHandler.valid())
                function.set_error_handler(errorHandler);
            return function(event->key).get<sol::optional<bool>>().value_or(false); // Empty if the function failed.
        } catch (const sol::error &e) {
            MM_ERROR_IN(ScriptingSystem::ScriptingLogCategory, "An unexpected error has occurred: {}", e.what());
        }
    }

    return false;
}
