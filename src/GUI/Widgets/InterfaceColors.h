#pragma once

#include <array>

#include "Engine/Objects/CharacterEnums.h"

#include "Library/Color/Color.h"

#include "Utility/IndexedArray.h"

extern const Color ui_mainmenu_copyright_color;
extern const Color ui_character_default_text_color;
extern const Color ui_character_skill_highlight_color;
extern const Color ui_character_header_text_color;
extern const Color ui_character_bonus_text_color;
extern const Color ui_character_bonus_text_color_neg;
extern const Color ui_character_skill_upgradeable_color;
extern const Color ui_character_skill_default_color;
extern const Color ui_character_stat_default_color;
extern const Color ui_character_stat_buffed_color;
extern const Color ui_character_stat_debuffed_color;
extern const Color ui_character_skillinfo_can_learn;
extern const Color ui_character_skillinfo_can_learn_gm;
extern const Color ui_character_skillinfo_cant_learn;
extern const Color ui_character_condition_normal_color;
extern const Color ui_character_condition_light_color;
extern const Color ui_character_condition_moderate_color;
extern const Color ui_character_condition_severe_color;
extern const std::array<Color, 6> ui_character_award_color;
extern const Color ui_game_minimap_outline_color;
extern const Color ui_game_minimap_actor_friendly_color;
extern const Color ui_game_minimap_actor_hostile_color;
extern const Color ui_game_minimap_actor_corpse_color;
extern const Color ui_game_minimap_decoration_color_1;
extern const Color ui_game_minimap_projectile_color;
extern const Color ui_game_minimap_treasure_color;
extern const Color ui_gamemenu_video_gamma_title_color;
extern const Color ui_gamemenu_keys_action_name_color;
extern const Color ui_gamemenu_keys_key_selection_blink_color_1;
extern const Color ui_gamemenu_keys_key_selection_blink_color_2;
extern const Color ui_gamemenu_keys_key_default_color;
extern const Color ui_book_quests_title_color;
extern const Color ui_book_quests_text_color;
extern const Color ui_book_autonotes_title_color;
extern const Color ui_book_autonotes_text_color;
extern const Color ui_book_map_title_color;
extern const Color ui_book_map_coordinates_color;
extern const Color ui_book_calendar_title_color;
extern const Color ui_book_calendar_time_color;
extern const Color ui_book_calendar_day_color;
extern const Color ui_book_calendar_month_color;
extern const Color ui_book_calendar_year_color;
extern const Color ui_book_calendar_moon_color;
extern const Color ui_book_calendar_location_color;
extern const Color ui_book_journal_title_color;
extern const Color ui_book_journal_text_color;
extern const Color ui_book_journal_text_shadow;
extern const Color ui_game_dialogue_npc_name_color;
extern const Color ui_game_dialogue_option_highlight_color;
extern const Color ui_game_dialogue_option_normal_color;
extern const Color ui_house_player_cant_interact_color;

extern const IndexedArray<Color, CHARACTER_BUFF_FIRST, CHARACTER_BUFF_LAST> ui_game_character_record_playerbuff_colors;

/**
 * @offset 0x417AD4
 */
Color GetSkillColor(Class uPlayerClass, Skill uPlayerSkillType, Mastery skill_mastery);

Color GetConditionDrawColor(Condition uConditionIdx);
Color UI_GetHealthManaAndOtherQualitiesStringColor(int current_pos, int base_pos);
