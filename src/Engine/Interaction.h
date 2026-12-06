#pragma once

#include "Engine/Pid.h"

void ItemInteraction(int item_id);
bool CanInteractWithActor(int id);
void InteractWithActor(int id);

/**
 * Runs a decoration's event, if it has one.
 *
 * @param id                            Decoration index in `pLevelDecorations`.
 * @param pid                           Decoration's pid.
 * @param actingCharacterIndex          Index of the character that the event's `CHOOSE_ACTIVE` stands for, or -1 for
 *                                      the party's active character.
 */
void DecorationInteraction(int id, Pid pid, int actingCharacterIndex = -1);

void DoInteractionWithTopmostZObject(Pid pid);
