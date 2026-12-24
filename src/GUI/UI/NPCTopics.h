#pragma once

#include <string>
#include <vector>

#include "Engine/Tables/NPCTable.h"
#include "GUI/GUIDialogues.h"

class GUIWindow;

std::string npcDialogueOptionString(DialogueId topic, NPCData *npcData);

/**
 * @param topic                         Topic of the option the player clicked.
 * @param npcData                       NPC the party talks to.
 * @return                              The topic, or `DIALOGUE_NULL` for a scripted topic that the NPC's script has
 *                                      taken away, whose option shows no text.
 */
DialogueId selectableNPCTopic(DialogueId topic, NPCData *npcData);

std::vector<DialogueId> prepareScriptedNPCDialogueTopics(NPCData *npcData);

/**
 * Acts on a scripted topic: runs its event, or has the Oracle give back a lost quest item, or opens the Arena, a
 * guild's offer or a teacher's offer.
 *
 * @param topic                         Scripted topic the player clicked.
 * @param npcData                       NPC the party talks to.
 * @return                              The dialogue to show with its options, `DIALOGUE_MAIN` to keep the topics, or
 *                                      `DIALOGUE_NULL` to end the conversation, when the party goes back into an Arena
 *                                      fight.
 */
[[nodiscard]] DialogueId handleScriptedNPCTopicSelection(DialogueId topic, NPCData *npcData);
std::vector<DialogueId> listNPCDialogueOptions(DialogueId topic);

/**
 * Acts on an option of an NPC's dialogue that isn't scripted, like joining a guild, learning a mastery, an Arena fight,
 * a hireling's ability, or hiring and firing.
 *
 * @param topic                         Option the player clicked.
 * @param npcData                       NPC the party talks to.
 * @param conversation                  Window of the conversation.
 * @return                              Whether that ends the conversation, which the caller does then.
 */
[[nodiscard]] bool selectSpecialNPCTopicSelection(DialogueId topic, NPCData *npcData, GUIWindow *conversation);

extern int gold_transaction_amount;
