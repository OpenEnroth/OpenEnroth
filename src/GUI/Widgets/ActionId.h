#pragma once

#include <type_traits>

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
