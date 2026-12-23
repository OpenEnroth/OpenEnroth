#pragma once

#include <memory>
#include <string>

#include "Io/KeyboardController.h"
#include "Io/KeyboardActionMapping.h"

#include "Core/Time/Duration.h"

#include "Library/Platform/Interface/PlatformEnums.h"

class GUIWindow;

/**
 * How the player ended a text input, see `GUIWindow::textInputFinishedEvent()`.
 */
enum class TextInputResult {
    TEXT_INPUT_CONFIRMED,
    TEXT_INPUT_CANCELLED,
};
using enum TextInputResult;

namespace Io {
    // Handles events from OSWindow through GameWindowHandler/IKeyboardController
    //      and maps it to game actions/events using KeyboardActionMapping
class KeyboardInputHandler {
 public:
    KeyboardInputHandler(KeyboardController *controller, std::shared_ptr<KeyboardActionMapping> actionMapping) {
        this->controller = controller;
        this->actionMapping = actionMapping;

        lastKeyPressed = PlatformKey::KEY_NONE;
        inputType = TEXT_INPUT_NONE;
        window = nullptr;
    }

    bool IsRunKeyToggled() const;
    bool IsTurnStrafingToggled() const;
    bool IsStealingToggled() const;
    bool IsTakeAllToggled() const;
    bool IsAdventurerBackcycleToggled() const;
    bool IsSpellBackcycleToggled() const;
    bool IsCastOnClickToggled() const;

    void GenerateInputActions();

    inline PlatformKey LastPressedKey() const {
        return lastKeyPressed;
    }

    void StartTextInput(TextInputType type, int max_string_len, GUIWindow *pWindow);
    bool ProcessTextInput(PlatformKey key, int c);
    void EndTextInput();

    /**
     * Ends text input, but only if it was started for the passed window. Windows that start text input call
     * this as they go away, so that the handler is never left pointing at a dead window.
     *
     * Passing the window matters. A window that's closing might not be the one the player is typing into, and
     * ending someone else's input session would drop the text they'd entered.
     *
     * @param window                    Window that's going away.
     */
    void EndTextInput(GUIWindow *window);

    /**
     * @return                          Whether the keys go to a window as text, or as the binding that the key bindings
     *                                  page waits for.
     */
    [[nodiscard]] bool isTextInputActive() const {
        return inputType != TEXT_INPUT_NONE;
    }

    /**
     * @param window                    Window to ask about.
     * @return                          Whether the player types into the window.
     */
    [[nodiscard]] bool isTextInputActive(const GUIWindow *window) const {
        return isTextInputActive() && this->window == window;
    }

    const std::string &GetTextInput() const;
    void SetTextInput(std::string_view text);

 private:
    /**
     * Ends the text input and lets its window know, which can start another one.
     *
     * @param result                    How the player ended it.
     */
    void finishTextInput(TextInputResult result);
    void GenerateActions(bool isPaused);
    void ProcessPausedAction(InputAction action);
    void ProcessGameplayAction(InputAction action);

    KeyboardController *controller = nullptr;
    std::shared_ptr<KeyboardActionMapping> actionMapping;

    PlatformKey lastKeyPressed = PlatformKey::KEY_NONE;
    Duration keydelaytimer;
    int max_input_string_len = 0;
    std::string pPressedKeysBuffer;
    TextInputType inputType = TEXT_INPUT_NONE;
    GUIWindow *window = nullptr;
};
}  // namespace Io

extern std::shared_ptr<Io::KeyboardInputHandler> keyboardInputHandler;
