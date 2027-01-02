#pragma once

#include "Engine/Objects/CharacterEnums.h"

#include "PopupSource.h"

class Character;

/**
 * @param character                     A character.
 * @param skill                         A skill.
 * @return                              Subject with a popup that describes the skill, its masteries and the character's
 *                                      bonus.
 * @offset 0x417BB5
 */
[[nodiscard]] PopupSubject skillSubject(const Character &character, Skill skill);
