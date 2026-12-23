#pragma once

#include <optional>
#include <string>

#include "Engine/Evt/EvtContinuation.h"
#include "Engine/Evt/EvtEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/DialoguePanel.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Widget.h"

/**
 * Text that an event or an NPC shows at the bottom of the 3D view without topics, closed by a letter, a digit, Space,
 * Return or Escape. The status bar is empty while it's shown.
 */
class GUIWindow_BranchlessDialogue : public GameScreenOverlay {
 public:
    GUIWindow_BranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation);
    virtual ~GUIWindow_BranchlessDialogue() override;

    virtual void updateWidgets() override;

    /**
     * Closes the dialogue, see `releaseBranchlessDialogue()`.
     */
    virtual void escape() override;

    /**
     * @param event                     The press.
     * @return                          Whether the dialogue keeps the key from the game screen: every key but the one
     *                                  that makes the next character active, and that one too if it closes the
     *                                  dialogue.
     */
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override;

    /**
     * Closes the dialogue for the keys that do that, held ones included.
     *
     * @param event                     The press.
     * @return                          Whether the key was one of those.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;

    EvtOpcode opcode() const {
        return _opcode;
    }

    [[nodiscard]] std::optional<EvtContinuation> continuation() const {
        return _continuation;
    }

 private:
    /**
     * Area over the whole screen that closes the dialogue of `EVENT_PressAnyKey` for a left press.
     */
    class ClickArea : public Widget {
     public:
        explicit ClickArea(GUIWindow_BranchlessDialogue *dialogue) : _dialogue(dialogue) {}

        virtual bool mousePressEvent(const WidgetMouseEvent &event) override;

     private:
        GUIWindow_BranchlessDialogue *_dialogue = nullptr;
    };

 private:
    EvtOpcode _opcode = EVENT_Invalid;
    std::optional<EvtContinuation> _continuation;
    DialoguePanel _panel;
    ClickArea _clickArea{this};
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
