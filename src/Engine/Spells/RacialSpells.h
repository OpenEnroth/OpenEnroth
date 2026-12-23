#pragma once

#include "Core/Time/Duration.h"

#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/SpriteEnums.h"
#include "Engine/Pid.h"

#include "SpellEnums.h"

struct SpriteObject;

/**
 * @param spell                         A racial ability.
 * @return                              The projectile the ability flies as, or `SPRITE_NULL` when it has none.
 */
SpriteId racialSpellSprite(SpellId spell);

/**
 * Dragon Fear at Master and Grandmaster. Master frightens every monster within 512 of the party, Grandmaster every
 * monster in view. The undead are not afraid.
 *
 * @param mastery                       Mastery of the Dragon skill.
 * @param skillLevel                    Points in the Dragon skill.
 */
void castDragonFearAround(Mastery mastery, int skillLevel);

/**
 * Dragon Wing Buffet. Every monster in view within 2048 that is not in the middle of an attack flinches and is thrown
 * away from the party. Boulders stay where they are.
 */
void castDragonWingBuffet();

/**
 * What Blind, Charm and Fear do when their projectile lands.
 *
 * @param object                        The projectile.
 * @param target                        What it hit.
 * @return                              Whether a monster took the effect.
 */
bool applyRacialSpellImpact(const SpriteObject &object, Pid target);
