#pragma once

#include <optional>
#include <string>

#include "Engine/Evt/EvtContinuation.h"
#include "Engine/Evt/EvtEnums.h"

#include "GUI/Screen.h"
#include "GUI/UI/DialogueTextWidget.h"
#include "GUI/UI/GameScreen/InGameScreen.h"
#include "GUI/Widgets/Button.h"

/**
 * Button of a dialogue that a letter, a digit, Space, Return, Escape or the interaction key clicks while it has the
 * focus. It takes the repeats of a held key other than Escape without a click, since the key can be held for something
 * else, like the interaction key that opened the dialogue.
 */
class AnyKeyButton : public Button {
 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
};

/**
 * Text that an event or an NPC shows at the bottom of the 3D view without topics, closed by the keys of `AnyKeyButton`.
 * The status bar is empty while it's shown.
 */
class BranchlessDialogueScreen : public InGameScreen {
 public:
    BranchlessDialogueScreen(EvtOpcode opcode, std::optional<EvtContinuation> continuation);
    virtual ~BranchlessDialogueScreen() override;

    virtual void close() override;

    virtual void updateWidgets() override;

    /**
     * Closes the dialogue, see `releaseBranchlessDialogue()`.
     */
    virtual void escape() override;

    [[nodiscard]] virtual std::optional<std::string> statusPrompt() const override;

    [[nodiscard]] std::optional<EvtContinuation> continuation() const {
        return _continuation;
    }

 private:
    std::optional<EvtContinuation> _continuation;
    DialogueTextWidget _dialogueText;
    AnyKeyButton _closeButton; // Over the whole screen for `EVENT_PressAnyKey`. Otherwise only the keys click it.
};

/**
 * @param opcode                        Command that opens the dialogue, `EVENT_PressAnyKey` or `EVENT_InputString`, or
 *                                      `EVENT_Invalid` for an NPC's catchphrase.
 * @param continuation                  Event paused on the dialogue, or none for a catchphrase.
 */
void startBranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation);

/**
 * Closes the dialogue, returns to the game screen and resumes the event paused on the dialogue, if there is one.
 */
void releaseBranchlessDialogue();
