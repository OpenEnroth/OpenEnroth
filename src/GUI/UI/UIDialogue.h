#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Engine/ArenaEnums.h"
#include "Engine/PartyEnums.h"

#include "GUI/Screen.h"
#include "GUI/UI/ColumnPage.h"
#include "GUI/UI/DialogueOptionList.h"
#include "GUI/UI/DialoguePanel.h"
#include "GUI/UI/GameScreen/GameScreenOverlay.h"
#include "GUI/UI/GameScreen/ScreenColumn.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/GuiTimer.h"
#include "GUI/Widgets/Picture.h"
#include "GUI/GUIDialogues.h"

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
class DialogueScreen : public GameScreenOverlay {
 public:
    explicit DialogueScreen(DialogWindowType type);
    virtual ~DialogueScreen() override;

    virtual void close() override;

    /**
     * Ends the conversation. Somebody who was told to leave the party in it leaves now, see
     * `npcIdToDismissAfterDialogue`.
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
     * Shows that the Arena Master summons the monsters, and then starts the fight, which ends the conversation.
     *
     * @param level                     Level of the fight.
     */
    void startArenaFight(ArenaLevel level);

    virtual void updateWidgets() override;

 private:
    [[nodiscard]] std::string spokenText(NPCData *npc) const;

 private:
    DialogueId _displayedDialogue = DIALOGUE_MAIN;
    ColumnPage _conversation;
    DialogueOptionList _options;
    ScreenColumn _column;
    Button _exit;
    DialoguePanel _panel;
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

