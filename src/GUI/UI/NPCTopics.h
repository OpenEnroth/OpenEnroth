#pragma once

#include <string>
#include <vector>

#include "Engine/Tables/NPCTable.h"
#include "GUI/GUIDialogues.h"

std::string npcDialogueOptionString(DialogueId topic, NPCData *npcData);

/**
 * @param topic                         Topic of the option the player clicked.
 * @param npcData                       NPC the party talks to.
 * @return                              The topic, or `DIALOGUE_NULL` for a scripted topic that the NPC's script has
 *                                      taken away, whose option shows no text.
 */
DialogueId selectableNPCTopic(DialogueId topic, NPCData *npcData);

std::vector<DialogueId> prepareScriptedNPCDialogueTopics(NPCData *npcData);

DialogueId handleScriptedNPCTopicSelection(DialogueId topic, NPCData *npcData);
std::vector<DialogueId> listNPCDialogueOptions(DialogueId topic);

void selectSpecialNPCTopicSelection(DialogueId topic, NPCData* npcData);

extern int gold_transaction_amount;
