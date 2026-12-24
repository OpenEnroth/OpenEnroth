#pragma once

#include <memory>
#include <utility>

#include "Io/KeyboardController.h"
#include "Io/KeyboardActionMapping.h"

namespace Io {
/**
 * What the keys do for as long as they're held: they move the party, and Shift and Ctrl change what other input does.
 */
class KeyboardInputHandler {
 public:
    KeyboardInputHandler(KeyboardController *controller, std::shared_ptr<KeyboardActionMapping> actionMapping) :
        controller(controller), actionMapping(std::move(actionMapping)) {}

    bool IsRunKeyToggled() const;
    bool IsTurnStrafingToggled() const;
    bool IsStealingToggled() const;
    bool IsTakeAllToggled() const;
    bool IsAdventurerBackcycleToggled() const;
    bool IsSpellBackcycleToggled() const;
    bool IsCastOnClickToggled() const;

    /**
     * Moves the party while the keys for it are held, unless the time stands still or a screen is open.
     */
    void GenerateInputActions();

 private:
    /**
     * @param action                    Action to check.
     * @return                          Whether a key of the action is held.
     */
    [[nodiscard]] bool isHeld(InputAction action) const;

    KeyboardController *controller = nullptr;
    std::shared_ptr<KeyboardActionMapping> actionMapping;
};
}  // namespace Io

extern std::shared_ptr<Io::KeyboardInputHandler> keyboardInputHandler;
