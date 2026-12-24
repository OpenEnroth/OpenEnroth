#pragma once

#include <type_traits>

#include "Library/Platform/Interface/PlatformEnums.h"

/**
 * Something that the player does with a key, one of the values of an enum of the program. The widgets only pass it to
 * the `KeyLookup`, which knows the enum.
 */
class ActionId {
 public:
    template<class Enum> requires std::is_enum_v<Enum>
    ActionId(Enum action) : _value(static_cast<int>(action)) {} // NOLINT: intentionally implicit.

    /**
     * @return                          The value the id was made from.
     */
    template<class Enum> requires std::is_enum_v<Enum>
    [[nodiscard]] Enum as() const {
        return static_cast<Enum>(_value);
    }

    friend bool operator==(ActionId l, ActionId r) = default;

 private:
    int _value;
};

/**
 * What the keys do in the widgets of the library that use them.
 */
enum class NavigationAction {
    NAVIGATION_UP,
    NAVIGATION_DOWN,
    NAVIGATION_LEFT,
    NAVIGATION_RIGHT,
    NAVIGATION_SELECT, // Activates the current item of a list.
    NAVIGATION_CANCEL, // Ends the edit of a text field without its text.
};
using enum NavigationAction;

/**
 * Tells the widgets what the keys do. The program makes one with the player's key bindings.
 */
class KeyLookup {
 public:
    virtual ~KeyLookup() = default;

    /**
     * @param action                    An action of the program, see `Shortcut::setActions()`.
     * @param key                       Key that is pressed.
     * @return                          Whether the key is bound to the action.
     */
    [[nodiscard]] virtual bool isBound(ActionId action, PlatformKey key) const = 0;

    /**
     * @param action                    What a widget with the focus can do with a key.
     * @param key                       Key that is pressed.
     * @return                          Whether the key does that.
     */
    [[nodiscard]] virtual bool isNavigationKey(NavigationAction action, PlatformKey key) const = 0;
};
