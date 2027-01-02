#pragma once

#include <cstdint>

#include "GUI/Toolkit/ActionId.h"
#include "GUI/Toolkit/Clock.h"
#include "GUI/Toolkit/KeyLookup.h"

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
    [[nodiscard]] virtual std::int64_t tickCount() const override;
};
