#pragma once

#include <string>
#include <vector>

#include "Engine/ArenaEnums.h"
#include "Engine/Tables/NPCTable.h"

#include "GUI/GUIDialogues.h"

std::string npcTopicText(DialogueId topic, NPCData *npcData);

/**
 * @param topic                         Topic the player clicked.
 * @param npcData                       NPC the party talks to.
 * @return                              The topic, or `DIALOGUE_NULL` for a scripted topic that the NPC's script has
 *                                      taken away, which shows no text.
 */
DialogueId selectableNPCTopic(DialogueId topic, NPCData *npcData);

std::vector<DialogueId> prepareScriptedNPCDialogueTopics(NPCData *npcData);

/**
 * Acts on a scripted topic: runs its event, or has the Oracle give back a lost quest item, or opens the Arena, a
 * guild's offer or a teacher's offer.
 *
 * @param topic                         Scripted topic the player clicked.
 * @param npcData                       NPC the party talks to.
 * @return                              The dialogue to show with its topics, `DIALOGUE_MAIN` to keep the topics, or
 *                                      `DIALOGUE_NULL` to end the conversation, when the party goes back into an Arena
 *                                      fight.
 */
[[nodiscard]] DialogueId handleScriptedNPCTopicSelection(DialogueId topic, NPCData *npcData);

/**
 * @param dialogue                      Dialogue that `handleScriptedNPCTopicSelection()` returned.
 * @return                              Topics to show with it.
 */
[[nodiscard]] std::vector<DialogueId> listNPCTopics(DialogueId dialogue);

/**
 * Acts on a topic of an NPC's dialogue that isn't scripted, like joining a guild, learning a mastery, a hireling's
 * ability, or hiring and firing.
 *
 * @param topic                         Topic the player clicked.
 * @param npcData                       NPC the party talks to.
 * @return                              Whether that ends the conversation, which the caller does then.
 */
[[nodiscard]] bool selectSpecialNPCTopicSelection(DialogueId topic, NPCData *npcData);

/**
 * Teleports the party into the arena and summons the monsters of a fight.
 *
 * @offset 0x4BC109
 *
 * @param level                         Level of the fight.
 */
void prepareArenaFight(ArenaLevel level);

extern int gold_transaction_amount;
