#pragma once

#include "Engine/Objects/Inventory.h"

/**
 * Uses the potion or the reagent that the party holds on an item of the active character: mixes two potions, recharges a
 * wand, hardens an item, enchants a weapon, or puts the reagent into a bottle.
 *
 * @param entry                         Item in the active character's inventory.
 * @return                              Whether the held item is one that goes with the item, also when that only made an
 *                                      error sound. Otherwise nothing happened, and nothing does while the character
 *                                      can't act.
 */
bool useHeldItemOn(InventoryEntry entry);
