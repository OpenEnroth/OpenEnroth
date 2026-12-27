#pragma once

#include <memory>
#include <utility>

#include "Io/InputTracker.h"
#include "Io/KeyboardActionMapping.h"

namespace Io {
/**
 * What the keys do for as long as they're held. They move the party, and Shift and Ctrl change what other input does.
 */
class KeyboardInputHandler {
 public:
    KeyboardInputHandler(InputTracker *inputTracker, std::shared_ptr<KeyboardActionMapping> actionMapping) :
        inputTracker(inputTracker), actionMapping(std::move(actionMapping)) {}

    bool IsRunKeyToggled() const;
    bool IsTurnStrafingToggled() const;
    bool IsStealingToggled() const;
    bool IsTakeAllToggled() const;
    bool IsAdventurerBackcycleToggled() const;
    bool IsSpellBackcycleToggled() const;
    bool IsCastOnClickToggled() const;

    /**
     * Moves the party while the keys for it are held, and turns the camera with the gamepad's right stick in mouse
     * look, unless the time stands still or a screen is open.
     */
    void GenerateInputActions();

 private:
    /**
     * @param action                    Action to check.
     * @return                          Whether a key of the action is held.
     */
    [[nodiscard]] bool isHeld(InputAction action) const;

    /**
     * Turns the camera by how far the gamepad's right stick is pushed in this frame. Does nothing without mouse look.
     */
    void turnCamera();

    InputTracker *inputTracker = nullptr;
    std::shared_ptr<KeyboardActionMapping> actionMapping;
};
} // namespace Io

extern std::shared_ptr<Io::KeyboardInputHandler> keyboardInputHandler;
