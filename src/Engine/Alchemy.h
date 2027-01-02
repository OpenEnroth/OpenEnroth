#pragma once

#include "Engine/Objects/Inventory.h"

/**
 * Uses the potion or the reagent that the party holds on an item of the active character. That mixes two potions,
 * recharges a wand, hardens an item, enchants a weapon, or puts the reagent into a bottle.
 *
 * @param entry                         Item in the inventory of a character.
 * @return                              Whether the held item is one that goes with the item, also when that only made
 *                                      an error sound. Otherwise nothing happened, and nothing does while the character
 *                                      can't act, or with another character's item.
 */
bool useHeldItemOn(InventoryEntry entry);
