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
 * Text that an event or an NPC shows at the bottom of the 3D view without topics, closed by any key that types, Return
 * or Escape. The dialogue takes the keys, so the windows under it take no shortcuts. The status bar is empty while
 * it's shown.
 */
class GUIWindow_BranchlessDialogue : public GameScreenOverlay {
 public:
    GUIWindow_BranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation);
    virtual ~GUIWindow_BranchlessDialogue() override;

    virtual void Update() override;

    /**
     * Closes the dialogue, see `releaseBranchlessDialogue()`.
     *
     * @return                          True.
     */
    virtual bool escape() override;

    EvtOpcode opcode() const {
        return _opcode;
    }

    [[nodiscard]] std::optional<EvtContinuation> continuation() const {
        return _continuation;
    }

 private:
    /**
     * Area over the whole screen that holds the dialogue's focus. A key that types a letter or a digit, Space and
     * Return close the dialogue in the next frame. For `EVENT_PressAnyKey` the area takes the mouse too, and a left
     * press anywhere closes the dialogue.
     */
    class AnyKeyArea : public Widget {
     public:
        explicit AnyKeyArea(GUIWindow_BranchlessDialogue *dialogue) : _dialogue(dialogue) {}

        virtual bool mousePressEvent(const WidgetMouseEvent &event) override;
        virtual bool keyPressEvent(const WidgetKeyEvent &event) override;

     private:
        GUIWindow_BranchlessDialogue *_dialogue = nullptr;
    };

 private:
    EvtOpcode _opcode = EVENT_Invalid;
    std::optional<EvtContinuation> _continuation;
    DialoguePanel _panel;
    AnyKeyArea _anyKey{this};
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
