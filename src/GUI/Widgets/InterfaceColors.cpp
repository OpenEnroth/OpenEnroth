#include "InterfaceColors.h"

#include <array>
#include <cassert>

#include "Engine/mm7_data.h"
#include "Engine/Objects/CharacterEnumFunctions.h"

#include "Library/Color/ColorTable.h"

constinit const Color ui_mainmenu_copyright_color = colorTable.White;
constinit const Color ui_character_default_text_color = colorTable.White;
constinit const Color ui_character_skill_highlight_color = colorTable.Red;
constinit const Color ui_character_header_text_color = colorTable.PaleCanary;
constinit const Color ui_character_bonus_text_color = colorTable.Green;
constinit const Color ui_character_bonus_text_color_neg = colorTable.Red;
constinit const Color ui_character_skill_upgradeable_color = colorTable.BoltBlue;
constinit const Color ui_character_skill_default_color = colorTable.Red;
constinit const Color ui_character_stat_default_color = colorTable.White;
constinit const Color ui_character_stat_buffed_color = colorTable.Green;
constinit const Color ui_character_stat_debuffed_color = colorTable.Scarlet;
constinit const Color ui_character_skillinfo_can_learn = colorTable.White;
constinit const Color ui_character_skillinfo_can_learn_gm = colorTable.Yellow;
constinit const Color ui_character_skillinfo_cant_learn = colorTable.Red;
constinit const Color ui_character_condition_normal_color = colorTable.White;
constinit const Color ui_character_condition_light_color = colorTable.Green;
constinit const Color ui_character_condition_moderate_color = colorTable.Sunflower;
constinit const Color ui_character_condition_severe_color = colorTable.Scarlet;
constinit const std::array<Color, 6> ui_character_award_color = {{colorTable.Magenta, colorTable.Malibu, colorTable.MoonRaker, colorTable.ScreaminGreen, colorTable.Canary, colorTable.Mimosa}};
constinit const Color ui_game_minimap_outline_color = colorTable.Blue;
constinit const Color ui_game_minimap_actor_friendly_color = colorTable.Green;
constinit const Color ui_game_minimap_actor_hostile_color = colorTable.Red;
constinit const Color ui_game_minimap_actor_corpse_color = colorTable.Yellow;
constinit const Color ui_game_minimap_decoration_color_1 = colorTable.White;
constinit const Color ui_game_minimap_projectile_color = colorTable.Red;
constinit const Color ui_game_minimap_treasure_color = colorTable.Blue;
constinit const Color ui_gamemenu_video_gamma_title_color = colorTable.PaleCanary;
constinit const Color ui_gamemenu_keys_action_name_color = colorTable.White;
constinit const Color ui_gamemenu_keys_key_selection_blink_color_1 = colorTable.Temptress;
constinit const Color ui_gamemenu_keys_key_selection_blink_color_2 = colorTable.Sunflower;
constinit const Color ui_gamemenu_keys_key_default_color = colorTable.White;
constinit const Color ui_book_quests_title_color = colorTable.White;
constinit const Color ui_book_quests_text_color = colorTable.White;
constinit const Color ui_book_autonotes_title_color = colorTable.White;
constinit const Color ui_book_autonotes_text_color = colorTable.White;
constinit const Color ui_book_map_title_color = colorTable.White;
constinit const Color ui_book_map_coordinates_color = colorTable.White;
constinit const Color ui_book_calendar_title_color = colorTable.White;
constinit const Color ui_book_calendar_time_color = colorTable.Tundora;
constinit const Color ui_book_calendar_day_color = colorTable.Tundora;
constinit const Color ui_book_calendar_month_color = colorTable.Tundora;
constinit const Color ui_book_calendar_year_color = colorTable.Tundora;
constinit const Color ui_book_calendar_moon_color = colorTable.Tundora;
constinit const Color ui_book_calendar_location_color = colorTable.Tundora;
constinit const Color ui_book_journal_title_color = colorTable.White;
constinit const Color ui_book_journal_text_color = colorTable.White;
constinit const Color ui_book_journal_text_shadow = colorTable.Black;
constinit const Color ui_game_dialogue_npc_name_color = colorTable.EasternBlue;
constinit const Color ui_game_dialogue_option_highlight_color = colorTable.Sunflower;
constinit const Color ui_game_dialogue_option_normal_color = colorTable.White;
constinit const Color ui_house_player_cant_interact_color = colorTable.PaleCanary;

constinit const IndexedArray<Color, CHARACTER_BUFF_FIRST, CHARACTER_BUFF_LAST> ui_game_character_record_playerbuff_colors = {
    {CHARACTER_BUFF_RESIST_AIR,         colorTable.Anakiwa},
    {CHARACTER_BUFF_BLESS,              colorTable.Mercury},
    {CHARACTER_BUFF_RESIST_BODY,        colorTable.FlushOrange},
    {CHARACTER_BUFF_RESIST_EARTH,       colorTable.Gray},
    {CHARACTER_BUFF_FATE,               colorTable.Mercury},
    {CHARACTER_BUFF_RESIST_FIRE,        colorTable.DarkOrange},
    {CHARACTER_BUFF_HAMMERHANDS,        colorTable.FlushOrange},
    {CHARACTER_BUFF_HASTE,              colorTable.DarkOrange},
    {CHARACTER_BUFF_HEROISM,            colorTable.Mercury},
    {CHARACTER_BUFF_RESIST_MIND,        colorTable.PurplePink},
    {CHARACTER_BUFF_PAIN_REFLECTION,    colorTable.MoonRaker},
    {CHARACTER_BUFF_PRESERVATION,       colorTable.Mercury},
    {CHARACTER_BUFF_REGENERATION,       colorTable.FlushOrange},
    {CHARACTER_BUFF_SHIELD,             colorTable.Anakiwa},
    {CHARACTER_BUFF_STONESKIN,          colorTable.Gray},
    {CHARACTER_BUFF_ACCURACY,           colorTable.PaleCanary},
    {CHARACTER_BUFF_ENDURANCE,          colorTable.PaleCanary},
    {CHARACTER_BUFF_INTELLIGENCE,       colorTable.PaleCanary},
    {CHARACTER_BUFF_LUCK,               colorTable.PaleCanary},
    {CHARACTER_BUFF_STRENGTH,           colorTable.PaleCanary},
    {CHARACTER_BUFF_PERSONALITY,        colorTable.PaleCanary},
    {CHARACTER_BUFF_SPEED,              colorTable.PaleCanary},
    {CHARACTER_BUFF_RESIST_WATER,       colorTable.AzureRadiance},
    {CHARACTER_BUFF_WATER_WALK,         colorTable.AzureRadiance},
};

//----- (004178FE) --------------------------------------------------------
Color UI_GetHealthManaAndOtherQualitiesStringColor(int actual_value,
                                                          int base_value) {
    uint16_t R, G, B;

    if (actual_value == base_value) {
        return colorTable.White; // Default - white.
    } else if (actual_value < base_value) {
        if (100 * actual_value / base_value >=
            25) {  // Yellow( current_pos > 1/4 )
            R = 255, G = 255, B = 100;
        } else {  // Red( current_pos < 1/4 )
            R = 255, G = 0, B = 0;
        }
    } else {  // Green
        R = 0, G = 255, B = 0;
    }

    return Color(R, G, B);
}

//----- (00417939) --------------------------------------------------------
Color GetConditionDrawColor(Condition uConditionIdx) {
    switch (uConditionIdx) {
        case CONDITION_ZOMBIE:
        case CONDITION_GOOD:
            return ui_character_condition_normal_color;

        case CONDITION_CURSED:
        case CONDITION_WEAK:
        case CONDITION_FEAR:
        case CONDITION_DRUNK:
        case CONDITION_INSANE:
        case CONDITION_POISON_WEAK:
        case CONDITION_DISEASE_WEAK:
            return ui_character_condition_light_color;

        case CONDITION_SLEEP:
        case CONDITION_POISON_MEDIUM:
        case CONDITION_DISEASE_MEDIUM:
        case CONDITION_PARALYZED:
        case CONDITION_UNCONSCIOUS:
            return ui_character_condition_moderate_color;

        case CONDITION_POISON_SEVERE:
        case CONDITION_DISEASE_SEVERE:
        case CONDITION_DEAD:
        case CONDITION_PETRIFIED:
        case CONDITION_ERADICATED:
            return ui_character_condition_severe_color;
        default:
            assert(false);
            return Color();
    }
}

Color GetSkillColor(Class uPlayerClass, Skill uPlayerSkillType, Mastery skill_mastery) {
    if (skillMaxMasteryPerClass[uPlayerClass][uPlayerSkillType] >= skill_mastery)
        return ui_character_skillinfo_can_learn;
    for (Class promotionClass : promotionsForClass(uPlayerClass))
        if (skillMaxMasteryPerClass[promotionClass][uPlayerSkillType] >= skill_mastery)
            return ui_character_skillinfo_can_learn_gm;
    return ui_character_skillinfo_cant_learn;
}
