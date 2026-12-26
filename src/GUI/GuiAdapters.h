#pragma once

#include "GUI/Widgets/ActionId.h"
#include "GUI/Widgets/Clock.h"
#include "GUI/Widgets/KeyLookup.h"

/**
 * Tells the widgets which keys the player bound to the game's `InputAction`s.
 */
class KeyBindingLookup : public KeyLookup {
 public:
    [[nodiscard]] virtual bool isBound(ActionId action, PlatformKey key) const override;
    [[nodiscard]] virtual bool isNavigationKey(NavigationAction action, PlatformKey key) const override;
};

/**
 * Clock of the platform, see `Platform::tickCount()`.
 */
class PlatformClock : public Clock {
 public:
    [[nodiscard]] virtual Duration time() const override;
};
