#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Engine/PartyEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/DialogueOptionList.h"
#include "GUI/UI/DialoguePanel.h"
#include "GUI/UI/NpcPortrait.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Picture.h"

class Actor;
struct NPCData;

enum class DialogWindowType {
    /** This one doesn't seem to be used on MM7, only creates the profession details & hire/fire topics. */
    DIALOG_WINDOW_HIRE_FIRE_SHORT = 1,

    /** Creates all appropriate dialog options, including scripted ones. */
    DIALOG_WINDOW_FULL = 3,
};
using enum DialogWindowType;

/**
 * Conversation with an NPC outside a house: the NPC's portrait and topics in the right column, and what the NPC says
 * at the bottom of the 3D view, over the world.
 */
class GUIWindow_Dialogue : public GameScreenOverlay {
 public:
    explicit GUIWindow_Dialogue(DialogWindowType type);
    virtual ~GUIWindow_Dialogue() override;

    virtual void close() override;

    /**
     * Ends the conversation, and dismisses the hireling it was dismissing.
     */
    virtual void escape() override;

    void setDisplayedDialogueType(DialogueId type) {
        _displayedDialogue = type;
    }

    DialogueId displayedDialogueType() {
        return _displayedDialogue;
    }

    /**
     * Replaces the topics, for a branch of the NPC's script, and gives them the conversation's focus.
     *
     * @param topics                    New topics.
     */
    void setTopics(const std::vector<DialogueId> &topics);

    /**
     * @param text                      What the NPC says until the conversation ends, whatever topic is shown.
     */
    void setSpokenText(std::string text) {
        _spokenText = std::move(text);
    }

    virtual void updateWidgets() override;

 private:
    [[nodiscard]] std::string spokenText(NPCData *npc) const;

 private:
    DialogueId _displayedDialogue = DIALOGUE_MAIN;
    std::optional<std::string> _spokenText; // Instead of what the topic says.
    NpcPortrait _portrait;
    Label _name;
    DialogueOptionList _options;
    Button _exit;
    DialoguePanel _panel;
};

void initializeNPCDialogue(int npcId, int bPlayerSaysHello, Actor *actor = nullptr);

/**
 * Drops the rest of the frame's input and starts a conversation with an actor's NPC. Does nothing without an active
 * character.
 *
 * @param actorId                       Actor to talk to.
 */
void startActorDialogue(int actorId);

extern int speakingNpcId;

