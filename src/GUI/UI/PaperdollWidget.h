#pragma once

#include <array>
#include <memory>

#include "Engine/HitMap.h"

#include "Utility/Ptr.h"

class Character;
class GraphicsImage;
struct Item;

extern HitMap<int> equipmentHitMap;

extern int bRingsShownInCharScreen; // 5118E0

extern std::array<std::shared_ptr<GraphicsImage>, 16> paperdoll_dbrds;

bool ringscreenactive();

void CharacterUI_LoadPaperdollTextures();

/**
 * Prepare textures of character doll with wetsuit on.
 *
 * @param characterIndex                0-based index of the character.
 * @offset 0x43EF2B
 */
void WetsuitOn(int characterIndex);

/**
 * Prepare textures of character doll with wetsuit off.
 *
 * @param characterIndex                0-based index of the character.
 * @offset 0x43F0BD
 */
void WetsuitOff(int characterIndex);

void CharacterUI_DrawPaperdoll(Character *player);
void CharacterUI_DrawPaperdollWithRingOverlay(Character *player);

/**
 * Draws the picture of an item: under the effect of a new enchantment, in red when it's broken, or in green when it
 * isn't identified.
 *
 * @param x                             Left edge of the picture on the screen.
 * @param y                             Top edge.
 * @param item                          Item to draw.
 * @param id                            Index of the item in the inventory, for `equipmentHitMap`. An unidentified item
 *                                      with a nonzero one is always green, otherwise the config decides.
 * @param item_texture                  Picture to draw, or null for the item's icon.
 * @param doZDraw                       Whether to add the picture to `equipmentHitMap`.
 */
void CharacterUI_DrawItem(int x, int y, Item *item, int id, Ptr<GraphicsImage> item_texture = nullptr, bool doZDraw = false);
