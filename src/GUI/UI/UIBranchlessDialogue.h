#pragma once

#include <optional>
#include <string>

#include "Engine/Evt/EvtContinuation.h"
#include "Engine/Evt/EvtEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/DialoguePanel.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/ComposedPicture.h"

/**
 * Button of a dialogue that a letter, a digit, Space, Return or Escape clicks while it has the focus. It keeps the
 * other keys from the game, except for the one that makes the next character active.
 */
class AnyKeyButton : public Button {
 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
};

/**
 * Text that an event or an NPC shows at the bottom of the 3D view without topics, closed by a letter, a digit, Space,
 * Return or Escape. The status bar is empty while it's shown.
 */
class GUIWindow_BranchlessDialogue : public GameScreenOverlay {
 public:
    GUIWindow_BranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation);
    virtual ~GUIWindow_BranchlessDialogue() override;

    virtual void close() override;

    /**
     * Closes the dialogue, see `releaseBranchlessDialogue()`.
     */
    virtual void escape() override;

    [[nodiscard]] std::optional<EvtContinuation> continuation() const {
        return _continuation;
    }

 private:
    std::optional<EvtContinuation> _continuation;
    DialoguePanel _panel;
    ComposedPicture _emptyStatusBar; // Hides the text of the game screen's.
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
