#pragma once

#include <optional>
#include <string>

#include "Engine/Evt/EvtContinuation.h"
#include "Engine/Evt/EvtEnums.h"

#include "GUI/Widgets/AnyKeyButton.h"
#include "GUI/Widgets/DialogueTextWidget.h"

#include "InGameScreen.h"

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
