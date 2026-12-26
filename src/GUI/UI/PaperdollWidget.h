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

void CharacterUI_DrawPaperdoll(Character *player);

/**
 * Draws the picture of an item. An item that was just enchanted, recharged or hardened glows. Otherwise a broken item is
 * red, and an unidentified one is green. Also counts down the time of the glow, and ends it.
 *
 * @param x                             Left edge of the picture on the screen.
 * @param y                             Top edge.
 * @param item                          Item to draw.
 * @param id                            Value for the picture in `equipmentHitMap`, the item's index in the inventory.
 *                                      When it isn't zero, an unidentified item is always green, otherwise the config
 *                                      decides.
 * @param item_texture                  Picture to draw, or null for the item's icon.
 * @param doZDraw                       Whether to add the picture to `equipmentHitMap`.
 */
void CharacterUI_DrawItem(int x, int y, Item *item, int id, Ptr<GraphicsImage> item_texture = nullptr, bool doZDraw = false);

void CharacterUI_DrawPaperdollWithRingOverlay(Character *player);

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

bool ringscreenactive();
