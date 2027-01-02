#pragma once

#include <string>

#include "Engine/Pid.h"

struct Vis_PIDAndDepth;

/**
 * @param object                        What the mouse points at in the world, and how far away it is.
 * @return                              Status bar hint for it, or an empty string.
 */
[[nodiscard]] std::string objectHint(const Vis_PIDAndDepth &object);

void ItemInteraction(int item_id);
bool CanInteractWithActor(int id);
void InteractWithActor(int id);
void DecorationInteraction(int id, Pid pid);
void DoInteractionWithTopmostZObject(Pid pid);

/**
 * Interacts with the object in front of the party that the keyboard picks, as the interact key does in the game
 * screen.
 */
void interactWithPickedObject();

/**
 * Makes the active character attack. Does nothing without an active character, or in turn-based mode while the
 * monsters act, while the party moves or while its actions are pending.
 */
void attackWithActiveCharacter();

/**
 * Makes the active character loot a dead actor or steal from a living one. Does nothing without an active character,
 * or in turn-based mode while the monsters act, while the party moves or while its actions are pending.
 *
 * @param actorId                       Actor to loot or steal from.
 */
void stealFromActor(int actorId);
