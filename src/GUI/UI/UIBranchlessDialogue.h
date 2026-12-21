#pragma once

#include <optional>
#include <string>

#include "Engine/Evt/EvtContinuation.h"
#include "Engine/Evt/EvtEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/DialoguePanel.h"
#include "GUI/UI/UIGameScreen.h"

/**
 * Text that an event or an NPC shows at the bottom of the 3D view without topics, closed by any key. The status bar
 * is empty while it's shown.
 */
class GUIWindow_BranchlessDialogue : public GameScreenOverlay {
 public:
    GUIWindow_BranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation);
    virtual ~GUIWindow_BranchlessDialogue() override;

    virtual void Update() override;

    [[nodiscard]] virtual bool takesEscape() const override {
        return true;
    }

    /**
     * Closes the dialogue, see `releaseBranchlessDialogue()`.
     */
    virtual void escape() override;

    EvtOpcode opcode() const {
        return _opcode;
    }

    [[nodiscard]] std::optional<EvtContinuation> continuation() const {
        return _continuation;
    }

 private:
    EvtOpcode _opcode = EVENT_Invalid;
    std::optional<EvtContinuation> _continuation;
    DialoguePanel _panel;
};

/**
 * @param opcode                        Command that opens the dialogue, `EVENT_PressAnyKey` or `EVENT_InputString`, or `EVENT_Invalid` for an
 *                                      NPC's catchphrase.
 * @param continuation                  Event paused on the dialogue, or none for a catchphrase.
 */
void startBranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation);

/**
 * Closes the dialogue, returns to the game screen and resumes the event paused on the dialogue, if there is one.
 */
void releaseBranchlessDialogue();
