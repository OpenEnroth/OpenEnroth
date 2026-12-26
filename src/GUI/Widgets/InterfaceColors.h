#pragma once

#include "Engine/Objects/CharacterEnums.h"

#include "Library/Color/Color.h"
#include "Library/Color/ColorTable.h"

inline constexpr Color ui_character_default_text_color = colorTable.White;
inline constexpr Color ui_character_header_text_color = colorTable.PaleCanary;
inline constexpr Color ui_character_bonus_text_color = colorTable.Green;

Color GetConditionDrawColor(Condition uConditionIdx);
Color UI_GetHealthManaAndOtherQualitiesStringColor(int current_pos, int base_pos);
