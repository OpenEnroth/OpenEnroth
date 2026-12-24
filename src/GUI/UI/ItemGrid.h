#pragma once

#include "Core/Time/Duration.h"

#include "Library/Geometry/Point.h"
#include "Library/Layout/ArtScale.h"
#include "Engine/Objects/Item.h"

#include "Utility/Ptr.h"

class GraphicsImage;

/**
 * @brief Calculate offsets for placing items in inventory grid.
 *
 * Inventory grid have 32x32 pixels cells. Items don't exactly fit into the grid, but are slightly smaller or larger.
 * The function calculates offsets for the item to be centered. Calculations are the same for height and width.
 *
 * @param dimension                     Width or height of the item.
 * @return                              Offset in pixels.
 */
int itemOffset(int dimension);

/**
 * @param mousePos                      Mouse position.
 * @param inventoryTopLeft              Top left position of the inventory grid.
 * @param heldItem						The Item the player is holding (if exists).
 *                                      If there is an item here, the mouse position is adjusted to snap to the center 
 *										of the grid cell rather than the edge. 
 *										If not, ItemId = ITEM_NULL, then the mouse position will not be adjusted
 *										for items.
 * @return                              Inventory grid position, in grid coordinates. Might be out of grid if the mouse
 *                                      position is out of grid.
 */
Pointi mapToInventoryGrid(Pointi mousePos, Pointi inventoryTopLeft, Item *heldItem = nullptr);

/**
 * Draws an item as the inventory shows it: with its enchantment animation while it's being enchanted, red when it's
 * broken, and green when it's unidentified and marked.
 *
 * @param art                           Where the item's image goes.
 * @param item                          The item.
 * @param texture                       Image of the item.
 * @param markUnidentified              Whether an unidentified item is drawn green.
 */
void drawInventoryItem(const ArtScale &art, Item *item, Ptr<GraphicsImage> texture, bool markUnidentified);

/**
 * Starts the enchantment animation of an item, in place of one that still runs.
 *
 * @param item                          The item.
 * @param aura                          Color of the animation, one of the `ITEM_AURA_EFFECT_*` flags.
 */
void startEnchantmentAnimation(Item *item, ItemFlag aura);

/**
 * Passes the time of the enchantment animation of the active character's items. It passes on any page of the character
 * screen, when a spell asks for an item, in the inventory over a chest or a shop, and in every house. In the other
 * screens it stands still.
 *
 * @param dt                            Time that passed.
 */
void passEnchantmentAnimationTime(Duration dt);

/**
 * Ends the enchantment animation of the active character's items if its time is over.
 */
void endEnchantmentAnimation();
