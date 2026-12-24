#include "GuiAdapters.h"

#include "Engine/EngineGlobals.h"

#include "Io/InputEnums.h"
#include "Io/KeyboardActionMapping.h"

#include "Library/Platform/Interface/Platform.h"

#include "Utility/IndexedArray.h"

static constexpr IndexedArray<InputAction, NAVIGATION_UP, NAVIGATION_CANCEL> navigationInputActions = {
    {NAVIGATION_UP,     INPUT_ACTION_DIALOG_UP},
    {NAVIGATION_DOWN,   INPUT_ACTION_DIALOG_DOWN},
    {NAVIGATION_LEFT,   INPUT_ACTION_DIALOG_LEFT},
    {NAVIGATION_RIGHT,  INPUT_ACTION_DIALOG_RIGHT},
    {NAVIGATION_SELECT, INPUT_ACTION_DIALOG_PRESS},
    {NAVIGATION_CANCEL, INPUT_ACTION_ESCAPE}
};

bool KeyBindingLookup::isBound(ActionId action, PlatformKey key) const {
    return keyboardActionMapping->isBound(action.as<InputAction>(), key);
}

bool KeyBindingLookup::isNavigationKey(NavigationAction action, PlatformKey key) const {
    return isBound(navigationInputActions[action], key);
}

Duration PlatformClock::time() const {
    return Duration::fromRealtimeMilliseconds(platform->tickCount());
}
