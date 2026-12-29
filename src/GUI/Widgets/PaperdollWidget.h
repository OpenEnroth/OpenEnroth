#pragma once

#include <array>
#include <memory>

#include "Engine/HitMap.h"

class Character;
class GraphicsImage;

extern HitMap<int> equipmentHitMap;

extern int bRingsShownInCharScreen; // 5118E0

extern std::array<std::shared_ptr<GraphicsImage>, 16> paperdoll_dbrds;

/**
 * @offset 0x43CC7C
 */
void CharacterUI_DrawPaperdoll(Character *player);

/**
 * @offset 0x43E825
 */
void CharacterUI_DrawPaperdollWithRingOverlay(Character *player);

/**
 * @offset 0x43BCA7
 */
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
