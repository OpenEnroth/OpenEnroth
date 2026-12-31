#pragma once

#include "Core/Time/Duration.h"

#include "Library/Geometry/Point.h"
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

Pointi mapFromInventoryGrid(Pointi gridPos, Pointi inventoryTopLeft);

/**
 * Draws the picture of an item. An item that was just enchanted, recharged or hardened glows. Otherwise a broken item
 * is red, and an unidentified one can be green.
 *
 * @param pos                           Top left corner of the picture on the screen.
 * @param item                          Item to draw.
 * @param texture                       Picture of the item, its icon or the one for the paperdoll.
 * @param markUnidentified              Whether an unidentified item is green.
 */
void drawInventoryItem(Pointi pos, Item *item, Ptr<GraphicsImage> texture, bool markUnidentified);

/**
 * Makes an item glow for two seconds, in place of a glow that it still has.
 *
 * @param item                          The item.
 * @param aura                          Color of the glow, one of the `ITEM_AURA_EFFECT_*` flags.
 */
void startEnchantmentAnimation(Item *item, ItemFlag aura);

/**
 * Counts down the time that enchanted items glow, and ends the glow of all of the party's items when it's over.
 *
 * @param dt                            Time that passed.
 */
void updateEnchantmentAnimation(Duration dt);
