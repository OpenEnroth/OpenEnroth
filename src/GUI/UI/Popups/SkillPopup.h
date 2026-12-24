#pragma once

#include "Engine/Objects/CharacterEnums.h"

#include "GUI/UI/Popups/PopupSource.h"

/**
 * @param characterIndex                Index of a character.
 * @param skill                         A skill.
 * @return                              Subject with a popup that describes the skill: what each mastery gives if the
 *                                      skill has texts for its masteries, in the colors of the ones that the
 *                                      character's class can reach, then the bonus on top of the skill's level if the
 *                                      character has one.
 */
[[nodiscard]] PopupSubject skillSubject(int characterIndex, Skill skill);
