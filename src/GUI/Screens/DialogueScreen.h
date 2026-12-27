#pragma once

#include <string>
#include <vector>

#include "Engine/ArenaEnums.h"
#include "Engine/GUIDialogues.h"

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Widgets/ColumnPageWidget.h"
#include "GUI/Widgets/DialogueTextWidget.h"
#include "GUI/Widgets/RightColumnWidget.h"
#include "GUI/Widgets/TopicListWidget.h"

#include "InGameScreen.h"

class Actor;
struct NPCData;

enum class DialogWindowType {
    /** This one doesn't seem to be used on MM7, only creates the profession details & hire/fire topics. */
    DIALOG_WINDOW_HIRE_FIRE_SHORT = 1,

    /** Creates all the topics that apply, the scripted ones included. */
    DIALOG_WINDOW_FULL = 3,
};
using enum DialogWindowType;

/**
 * Conversation with an NPC outside a house, with the NPC's portrait and topics in the right column, and what the NPC
 * says at the bottom of the 3D view, over the world.
 */
class DialogueScreen : public InGameScreen {
 public:
    explicit DialogueScreen(DialogWindowType type);
    virtual ~DialogueScreen() override;

    virtual void close() override;

    /**
     * Ends the conversation. Somebody who was told to leave the party in it leaves now, see
     * `npcIdToDismissAfterDialogue`.
     */
    virtual void escape() override;

    [[nodiscard]] DialogueId displayedDialogueType() const {
        return _displayedDialogue;
    }

    virtual void updateWidgets() override;

 private:
    void selectTopic(DialogueId topic);

    /**
     * Shows topics in place of the ones there, if any, and gives them the conversation's focus.
     *
     * @param topics                    Topics to show.
     */
    void showTopics(const std::vector<DialogueId> &topics);

    /**
     * Shows that the Arena Master summons the monsters, and then starts the fight, which ends the conversation.
     *
     * @param level                     Level of the fight.
     */
    void startArenaFight(ArenaLevel level);

    [[nodiscard]] std::string spokenText(NPCData *npc) const;

 private:
    DialogueId _displayedDialogue = DIALOGUE_MAIN;
    ColumnPageWidget _conversation;
    TopicListWidget _topics;
    RightColumnWidget _column;
    Button _exit;
    DialogueTextWidget _dialogueText;
    ArenaLevel _arenaLevel = ARENA_LEVEL_PAGE;
    GuiTimer _arenaTimer{page()};
};

void initializeNPCDialogue(int npcId, int bPlayerSaysHello, Actor *actor = nullptr);

/**
 * Starts a conversation with an actor's NPC. Does nothing without an active character.
 *
 * @param actorId                       Actor to talk to.
 */
void startActorDialogue(int actorId);

extern int speakingNpcId;

