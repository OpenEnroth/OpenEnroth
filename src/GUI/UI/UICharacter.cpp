#include "UICharacter.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/ItemEnumFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Data/AwardEnumFunctions.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Timer.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/AwardTable.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Data/AwardEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/GUIButton.h"
#include "GUI/Widgets/Button.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/ItemGrid.h"
#include "GUI/UI/UIInventory.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/GUIFont.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/IndexedArray.h"
#include "Utility/MapAccess.h"

void CharacterUI_LoadPaperdollTextures();

static void CharacterUI_DrawItem(Pointi offset, int x, int y, Item *item, int id, Ptr<GraphicsImage> item_texture = nullptr, bool doZDraw = false);

/**
 * Prepare textures of character doll with wetsuit on.
 *
 * @param characterIndex                0-based index of the character.
 * @offset 0x43EF2B
 */
static void WetsuitOn(int characterIndex);

/**
 * Prepare textures of character doll with wetsuit off.
 *
 * @param characterIndex                0-based index of the character.
 * @offset 0x43F0BD
 */
static void WetsuitOff(int characterIndex);

HitMap<int> equipmentHitMap;

int bRingsShownInCharScreen;  // 5118E0

Color ui_mainmenu_copyright_color;

Color ui_character_tooltip_header_default_color;
Color ui_character_default_text_color;
Color ui_character_skill_highlight_color;
Color ui_character_header_text_color;
Color ui_character_bonus_text_color;
Color ui_character_bonus_text_color_neg;
Color ui_character_skill_upgradeable_color;
Color ui_character_skill_default_color;
Color ui_character_stat_default_color;
Color ui_character_stat_buffed_color;
Color ui_character_stat_debuffed_color;
Color ui_character_skillinfo_can_learn;
Color ui_character_skillinfo_can_learn_gm;
Color ui_character_skillinfo_cant_learn;
Color ui_character_condition_normal_color;
Color ui_character_condition_light_color;
Color ui_character_condition_moderate_color;
Color ui_character_condition_severe_color;
std::array<Color, 6> ui_character_award_color;

Color ui_game_minimap_outline_color;
Color ui_game_minimap_actor_friendly_color;
Color ui_game_minimap_actor_hostile_color;
Color ui_game_minimap_actor_corpse_color;
Color ui_game_minimap_decoration_color_1;
Color ui_game_minimap_projectile_color;
Color ui_game_minimap_treasure_color;

Color ui_gamemenu_video_gamma_title_color;
Color ui_gamemenu_keys_action_name_color;
Color ui_gamemenu_keys_key_selection_blink_color_1;
Color ui_gamemenu_keys_key_selection_blink_color_2;
Color ui_gamemenu_keys_key_default_color;

Color ui_book_quests_title_color;
Color ui_book_quests_text_color;
Color ui_book_autonotes_title_color;
Color ui_book_autonotes_text_color;
Color ui_book_map_title_color;
Color ui_book_map_coordinates_color;

Color ui_book_calendar_title_color;
Color ui_book_calendar_time_color;
Color ui_book_calendar_day_color;
Color ui_book_calendar_month_color;
Color ui_book_calendar_year_color;
Color ui_book_calendar_moon_color;
Color ui_book_calendar_location_color;

Color ui_book_journal_title_color;
Color ui_book_journal_text_color;
Color ui_book_journal_text_shadow;

Color ui_game_dialogue_npc_name_color;
Color ui_game_dialogue_option_highlight_color;
Color ui_game_dialogue_option_normal_color;

Color ui_house_player_cant_interact_color;

void set_default_ui_skin_colors() {
    ui_mainmenu_copyright_color = colorTable.White;

    ui_character_tooltip_header_default_color = colorTable.PaleCanary;
    ui_character_default_text_color = colorTable.White;
    ui_character_header_text_color = colorTable.PaleCanary;
    ui_character_bonus_text_color = colorTable.Green;
    ui_character_bonus_text_color_neg = colorTable.Red;

    ui_character_skill_upgradeable_color = colorTable.BoltBlue;
    ui_character_skill_default_color = colorTable.Red;
    ui_character_skill_highlight_color = colorTable.Red;

    ui_character_stat_default_color = colorTable.White;
    ui_character_stat_buffed_color = colorTable.Green;
    ui_character_stat_debuffed_color = colorTable.Scarlet;

    ui_character_skillinfo_can_learn = colorTable.White;
    ui_character_skillinfo_can_learn_gm = colorTable.Yellow;
    ui_character_skillinfo_cant_learn = colorTable.Red;

    ui_character_condition_normal_color = colorTable.White;
    ui_character_condition_light_color = colorTable.Green;
    ui_character_condition_moderate_color = colorTable.Sunflower;
    ui_character_condition_severe_color = colorTable.Scarlet;

    ui_character_award_color[0] = colorTable.Magenta;
    ui_character_award_color[1] = colorTable.Malibu;
    ui_character_award_color[2] = colorTable.MoonRaker;
    ui_character_award_color[3] = colorTable.ScreaminGreen;
    ui_character_award_color[4] = colorTable.Canary;
    ui_character_award_color[5] = colorTable.Mimosa;

    ui_game_minimap_outline_color = colorTable.Blue;
    ui_game_minimap_actor_friendly_color = colorTable.Green;
    ui_game_minimap_actor_hostile_color = colorTable.Red;
    ui_game_minimap_actor_corpse_color = colorTable.Yellow;
    ui_game_minimap_decoration_color_1 = colorTable.White;
    ui_game_minimap_projectile_color = colorTable.Red;
    ui_game_minimap_treasure_color = colorTable.Blue;

    ui_gamemenu_video_gamma_title_color = colorTable.PaleCanary;
    ui_gamemenu_keys_action_name_color = colorTable.White;
    ui_gamemenu_keys_key_selection_blink_color_1 = colorTable.Temptress;
    ui_gamemenu_keys_key_selection_blink_color_2 = colorTable.Sunflower;
    ui_gamemenu_keys_key_default_color = colorTable.White;

    ui_book_quests_title_color = colorTable.White;
    ui_book_quests_text_color = colorTable.White;
    ui_book_autonotes_title_color = colorTable.White;
    ui_book_autonotes_text_color = colorTable.White;
    ui_book_map_title_color = colorTable.White;
    ui_book_map_coordinates_color = colorTable.White;

    ui_book_calendar_title_color = colorTable.White;
    ui_book_calendar_time_color = colorTable.Tundora;
    ui_book_calendar_day_color = colorTable.Tundora;
    ui_book_calendar_month_color = colorTable.Tundora;
    ui_book_calendar_year_color = colorTable.Tundora;
    ui_book_calendar_moon_color = colorTable.Tundora;
    ui_book_calendar_location_color = colorTable.Tundora;

    ui_book_journal_title_color = colorTable.White;
    ui_book_journal_text_color = colorTable.White;
    ui_book_journal_text_shadow = colorTable.Black;

    ui_game_dialogue_npc_name_color = colorTable.EasternBlue;
    ui_game_dialogue_option_highlight_color = colorTable.Sunflower;
    ui_game_dialogue_option_normal_color = colorTable.White;

    ui_house_player_cant_interact_color = colorTable.PaleCanary;
}

std::shared_ptr<GraphicsImage> paperdoll_drhs[4];
std::shared_ptr<GraphicsImage> paperdoll_dlhus[4];
std::shared_ptr<GraphicsImage> paperdoll_dlhs[4];
std::shared_ptr<GraphicsImage> paperdoll_dbods[5];
IndexedArray<std::array<std::array<std::shared_ptr<GraphicsImage>, 3>, 17>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_armor_texture;  // 0x511294
// int paperdoll_array_51132C[165];
std::shared_ptr<GraphicsImage> paperdoll_dlaus[5];
std::shared_ptr<GraphicsImage> paperdoll_dlads[4];
std::shared_ptr<GraphicsImage> paperdoll_flying_feet[22];      // 005115E0
IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 6>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_boots_texture;   // 511638
IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 10>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_cloak_collar_texture;
IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 10>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_cloak_texture;
IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 16>, BODY_TYPE_HUMAN_MALE, BODY_TYPE_HUMAN_FEMALE> paperdoll_helm_texture;   // 511698
IndexedArray<std::array<std::shared_ptr<GraphicsImage>, 7>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_belt_texture;   // 511718

const IndexedArray<std::array<std::array<int, 2>, 16>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Weapon = {  // 4E4C30
    {BODY_TYPE_HUMAN_MALE, {{
        {128, 205}, {30, 144}, {88, 85}, {0, 0}, {0, 0}, {0, 0}, {17, 104}, {0, 0},
        {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {131, 201}, {38, 158}, {98, 87}, {0, 0}, {0, 0}, {0, 0}, {21, 100}, {0, 0},
        {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {131, 216}, {29, 186}, {88, 119}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
        {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {123, 216}, {35, 184}, {98, 119}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
        {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    }}},
};

const IndexedArray<std::array<std::array<int, 2>, 7>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Boot = {  // 4E5490
    {BODY_TYPE_HUMAN_MALE, {{
        {0x0E, 0x11D}, {0x0D, 0x11D}, {0x0C, 0x10A}, {0x0A, 0xFF}, {0x0D, 0xF9}, {0x0C, 0x10E}, {0x0D, 0x137},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x14, 0x125}, {0x13, 0x122}, {0x15, 0x120}, {0x15, 0x114}, {0x13, 0x10A}, {0x11, 0x116}, {0x11, 0x13E},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x1D, 0x121}, {0x1C, 0x11F}, {0x1B, 0x11B}, {0x1C, 0x117}, {0x16, 0x116}, {0x1B, 0x11B}, {0x1B, 0x137},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x1F, 0x127}, {0x1F, 0x122}, {0x1B, 0x11B}, {0x1D, 0x117}, {0x1D, 0x116}, {0x1B, 0x11F}, {0x1D, 0x137},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_boots_indexByType = {
    {ITEM_LEATHER_BOOTS, 0},
    {ITEM_STEEL_PLATED_BOOTS, 1},
    {ITEM_RANGER_BOOTS, 2},
    {ITEM_KNIGHTS_BOOTS, 3},
    {ITEM_PALADIN_BOOTS, 4},
    {ITEM_ARTIFACT_SEVEN_LEAGUE_BOOTS, 5},
    {ITEM_ARTIFACT_HERMES_SANDALS, 6},
};
const std::unordered_map<int, ItemId> paperdoll_boots_typeByIndex = inverted(paperdoll_boots_indexByType);

const IndexedArray<std::array<std::array<int, 2>, 10>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Cloak = {  // 4E5570
    {BODY_TYPE_HUMAN_MALE, {{
        {0x11, 0x68}, {0x0F, 0x68}, {0x14, 0x71}, {0x19, 0x6B}, {0x21, 0x6F}, {0x05, 0x68}, {0x05, 0x68}, {0x14, 0x71},
        {0x03, 0x6B}, {0x0F, 0x6F},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x15, 0x64}, {0xB, 0x6B}, {0x0E, 0x67}, {0x15, 0x6B}, {0x1B, 0x6F}, {0x03, 0x6B}, {0, 0x6B}, {0xE, 0x67},
        {0, 0x6B}, {0x3, 0x6F},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x10, 0x8A}, {0x9, 0x8B}, {0x18, 0x98}, {0x25, 0x91}, {0x29, 0x90}, {0x08, 0x8A}, {0x9, 0x8B}, {0x18, 0x98},
        {0x3, 0x91}, {0x3, 0x90},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x14, 0x92}, {0x10, 0x92}, {0x15, 0x98}, {0x1F, 0x91}, {0x22, 0x90}, {0x08, 0x92}, {0x0C, 0x92}, {0x15, 0x98},
        {0x03, 0x91}, {0x03, 0x90},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_cloak_indexByType = {
    {ITEM_LEATHER_CLOAK, 0},
    {ITEM_HUNTSMANS_CLOAK, 1},
    {ITEM_RANGERS_CLOAK, 2},
    {ITEM_ELEGANT_CLOAK, 3},
    {ITEM_GLORIOUS_CLOAK, 4},
    {ITEM_RELIC_TWILIGHT, 5},
    {ITEM_ARTIFACT_CLOAK_OF_THE_SHEEP, 6},
    {ITEM_SPECIAL_SUN_CLOAK, 7},
    {ITEM_SPECIAL_MOON_CLOAK, 8},
    {ITEM_SPECIAL_VAMPIRES_CAPE, 9}
};
const std::unordered_map<int, ItemId> paperdoll_cloak_typeByIndex = inverted(paperdoll_cloak_indexByType);

const IndexedArray<std::array<std::array<int, 2>, 10>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_CloakCollar = {  // 4E56B0
    {BODY_TYPE_HUMAN_MALE, {{
        {0, 0}, {0x34, 0x64}, {0x21, 0x69}, {0x1D, 0x67}, {0x20, 0x67}, {0x21, 0x68}, {0x34, 0x64}, {0x21, 0x69},
        {0x1D, 0x67}, {0x1F, 0x67},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0, 0}, {0x35, 0x66}, {0x29, 0x68}, {0x1F, 0x68}, {0x1F, 0x6A}, {0x21, 0x6A}, {0x2B, 0x66}, {0x26, 0x68},
        {0x1F, 0x68}, {0x1F, 0x6A},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0, 0}, {0x30, 0x87}, {0x1E, 0x86}, {0x1B, 0x86}, {0x1C, 0x8A}, {0x21, 0x87}, {0x30, 0x87}, {0x1E, 0x86},
        {0x1B, 0x86}, {0x1C, 0x8A},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0, 0}, {0x38, 0x8A}, {0x24, 0x8B}, {0x1D, 0x8B}, {0x21, 0x8C}, {0x27, 0x8A}, {0x34, 0x8A}, {0x24, 0x8B},
        {0x25, 0x8B}, {0x21, 0x8C},
    }}},
};
// int dword_4E56B4;
const IndexedArray<std::array<std::array<int, 2>, 7>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Belt = {  // 4E57F0
    {BODY_TYPE_HUMAN_MALE, {{
        {0x3A, 0xB6}, {0x37, 0xB2}, {0x34, 0xB9}, {0x3A, 0xB9}, {0x37, 0xB7}, {0x38, 0xAC}, {0x37, 0xB7},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x3E, 0xAD}, {0x3A, 0xAC}, {0x37, 0xB0}, {0x3A, 0xB1}, {0x39, 0xB0}, {0x3C, 0xA5}, {0x39, 0xB0},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x3B, 0xD5}, {0x37, 0xD2}, {0x31, 0xD5}, {0x39, 0xD6}, {0x37, 0xD8}, {0x37, 0xD1}, {0x37, 0xD8},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x42, 0xD2}, {0x3F, 0xD0}, {0x3B, 0xD7}, {0x3C, 0xD5}, {0x3B, 0xD6}, {0x3E, 0xCF}, {0x36, 0xD6},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_belt_indexByType = {
    {ITEM_LEATHER_BELT, 0},
    {ITEM_FINE_BELT, 1},
    {ITEM_STRONG_BELT, 2},
    {ITEM_SILVER_BELT, 3},
    {ITEM_GILDED_BELT, 4},
    {ITEM_RELIC_TITANS_BELT, 5},
    {ITEM_ARTIFACT_HEROS_BELT, 6}
};
const std::unordered_map<int, ItemId> paperdoll_belt_typeByIndex = inverted(paperdoll_belt_indexByType);

const IndexedArray<std::array<std::array<int, 2>, 16>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Helm = {  // 4E58D0
    {BODY_TYPE_HUMAN_MALE, {{
        {0x3E, 0x1F}, {0x41, 0x2C}, {0x37, 0x2F}, {0x31, 0x32}, {0x37, 0x2A}, {0x39, 0x28}, {0x36, 0x34}, {0x41, 0x38},
        {0x40, 0x31}, {0x40, 0x21}, {0x40, 0x31}, {0x3C, 0x33}, {0x3D, 0x24}, {0x3A, 0x1A}, {0x37, 0x2A}, {0x41, 0x48},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x41, 0x1E}, {0x42, 0x2B}, {0x37, 0x2F}, {0x34, 0x30}, {0x39, 0x29}, {0x3A, 0x26}, {0x36, 0x34}, {0x41, 0x37},
        {0x42, 0x32}, {0x40, 0x21}, {0x40, 0x31}, {0x40, 0x2F}, {0x3E, 0x22}, {0x3B, 0x1A}, {0x39, 0x29}, {0x42, 0x47},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x3F, 0x47}, {0x41, 0x56}, {0x37, 0x59}, {0x32, 0x5E}, {0x37, 0x58}, {0x39, 0x54}, {0x34, 0x61}, {0x40, 0x61},
        {0x41, 0x5D}, {0x3E, 0x4F}, {0x3E, 0x5B}, {0x3D, 0x5B}, {0x3F, 0x4C}, {0x3B, 0x45}, {0x37, 0x58}, {0x41, 0x74},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x45, 0x45}, {0x46, 0x54}, {0x3A, 0x55}, {0x38, 0x58}, {0x3C, 0x54}, {0x3F, 0x52}, {0x39, 0x5B}, {0x45, 0x5C},
        {0x47, 0x5C}, {0x44, 0x4B}, {0x44, 0x57}, {0x43, 0x55}, {0x44, 0x4A}, {0x3E, 0x45}, {0x3C, 0x54}, {0x47, 0x70},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_helm_indexByType = {
    {ITEM_HORNED_HELM, 0},
    {ITEM_CONSCRIPTS_HELM, 1},
    {ITEM_FULL_HELM, 2},
    {ITEM_PHYNAXIAN_HELM, 3},
    {ITEM_MOGRED_HELM, 4},
    {ITEM_PEASANT_HAT, 5},
    {ITEM_TRAVELLERS_HAT, 6},
    {ITEM_FANCY_HAT, 7},
    {ITEM_CROWN, 8},
    {ITEM_NOBLE_CROWN, 9},
    {ITEM_REGAL_CROWN, 10},
    {ITEM_RELIC_TALEDONS_HELM, 11},
    {ITEM_RELIC_SCHOLARS_CAP, 12},
    {ITEM_RELIC_PHYNAXIAN_CROWN, 13},
    {ITEM_ARTIFACT_MINDS_EYE, 14},
    {ITEM_SPECIAL_SHADOWS_MASK, 15}
};
const std::unordered_map<int, ItemId> paperdoll_helm_typeByIndex = inverted(paperdoll_helm_indexByType);

const int pPaperdoll_Beards[4] = {  // 4E5AD0
    52,
    130,
    56,
    136,
};
const IndexedArray<std::array<int, 2>, BODY_TYPE_FIRST, BODY_TYPE_LAST> pPaperdoll_LeftHand = {  // 4E5AE0
    {BODY_TYPE_HUMAN_MALE, {0x67, 0x6A}},
    {BODY_TYPE_HUMAN_FEMALE, {0x65, 0x6C}},
    {BODY_TYPE_DWARF_MALE, {0x74, 0x8D}},
    {BODY_TYPE_DWARF_FEMALE, {0x74, 0x93}},
};
const IndexedArray<std::array<int, 2>, BODY_TYPE_FIRST, BODY_TYPE_LAST> pPaperdoll_SecondLeftHand = {  // 4E5B00
    {BODY_TYPE_HUMAN_MALE, {0x1A, 0x6B}},
    {BODY_TYPE_HUMAN_FEMALE, {0x28, 0x6D}},
    {BODY_TYPE_DWARF_MALE, {0x19, 0x8D}},
    {BODY_TYPE_DWARF_FEMALE, {0x20, 0x92}},
};
const IndexedArray<std::array<int, 2>, BODY_TYPE_FIRST, BODY_TYPE_LAST> pPaperdoll_RightHand = {  // 4E5B20
    {BODY_TYPE_HUMAN_MALE, {0x1E, 0x90}},
    {BODY_TYPE_HUMAN_FEMALE, {0x22, 0x9E}},
    {BODY_TYPE_DWARF_MALE, {0x19, 0xBA}},
    {BODY_TYPE_DWARF_FEMALE, {0x1F, 0xB8}},
};
const IndexedArray<std::array<int, 2>, BODY_TYPE_FIRST, BODY_TYPE_LAST> pPaperdollLeftEmptyHand = {  // 4E5B40
    {BODY_TYPE_HUMAN_MALE, {0x80, 0xCD}},
    {BODY_TYPE_HUMAN_FEMALE, {0x83, 0xC9}},
    {BODY_TYPE_DWARF_MALE, {0x83, 0xD8}},
    {BODY_TYPE_DWARF_FEMALE, {0x7B, 0xD8}},
};

int pPaperdoll_BodyX = 481;                  // 004E4C28
int pPaperdoll_BodyY = 0;                    // 004E4C2C
const IndexedArray<std::array<std::array<int, 2>, 17>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_Armor_Coord = {  // 4E4E30
    {BODY_TYPE_HUMAN_MALE, {{
        {0x2C, 0x67}, {0x30, 0x69}, {0x2D, 0x67}, {0x2C, 0x64}, {0x14, 0x66}, {0x22, 0x67}, {0x20, 0x66}, {0x25, 0x66},
        {0x12, 0x66}, {0x0A, 0x66}, {0x13, 0x64}, {0x0E, 0x64}, {0x0A, 0x63}, {0x14, 0x66}, {0x0A, 0x63}, {0x0A, 0x66},
        {0x25, 0x66},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x32, 0x68}, {0x32, 0x69}, {0x35, 0x69}, {0x33, 0x68}, {0x24, 0x67}, {0x30, 0x69}, {0x33, 0x68}, {0x31, 0x69},
        {0x19, 0x69}, {0x19, 0x6A}, {0x16, 0x66}, {0x16, 0x65}, {0x0F, 0x6B}, {0x24, 0x67}, {0x0F, 0x6B}, {0x19, 0x6A},
        {0x31, 0x69},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x2A, 0x8C}, {0x29, 0x8C}, {0x2A, 0x89}, {0x29, 0x86}, {0x12, 0x87}, {0x2D, 0x89}, {0x2A, 0x88}, {0x25, 0x87},
        {0x12, 0x8B}, {0x12, 0x8B}, {0x11, 0x8A}, {0x15, 0x87}, {0x09, 0x89}, {0x12, 0x87}, {0x09, 0x89}, {0x12, 0x8B},
        {0x25, 0x87},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x33, 0x90}, {0x32, 0x90}, {0x34, 0x91}, {0x32, 0x8E}, {0x21, 0x8B}, {0x31, 0x8B}, {0x33, 0x8E}, {0x2F, 0x8F},
        {0x16, 0x8D}, {0x18, 0x8C}, {0x19, 0x8C}, {0x1B, 0x8E}, {0x0C, 0x8C}, {0x21, 0x8B}, {0x0C, 0x8C}, {0x18, 0x8C},
        {0x2F, 0x8F},
    }}},
};
const std::unordered_map<ItemId, int> paperdoll_armor_indexByType = {
    {ITEM_LEATHER_ARMOR, 0},
    {ITEM_STUDDED_LEATHER, 1},
    {ITEM_OFFICERS_LEATHER, 2},
    {ITEM_REGNAN_LEATHER, 3},
    {ITEM_ROYAL_LEATHER, 4},
    {ITEM_CHAIN_MAIL, 5},
    {ITEM_STEEL_CHAIN_MAIL, 6},
    {ITEM_FINE_CHAIN_MAIL, 7},
    {ITEM_RESPLENDENT_CHAIN_MAIL, 8},
    {ITEM_GOLDEN_CHAIN_MAIL, 9},
    {ITEM_PLATE_ARMOR, 10},
    {ITEM_SPLENDID_PLATE_ARMOR, 11},
    {ITEM_NOBLE_PLATE_ARMOR, 12},
    {ITEM_RELIC_HARECKS_LEATHER, 13},
    {ITEM_ARTIFACT_YORUBA, 14},
    {ITEM_ARTIFACT_GOVERNORS_ARMOR, 15},
    {ITEM_ARTIFACT_ELVEN_CHAINMAIL, 16}
};
const std::unordered_map<int, ItemId> paperdoll_armor_typeByIndex = inverted(paperdoll_armor_indexByType);

const IndexedArray<std::array<std::array<int, 2>, 17>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_shoulder_coord = {  // 4E5050
    {BODY_TYPE_HUMAN_MALE, {{
        {0x64, 0x67}, {0x61, 0x67}, {0x65, 0x68}, {0x6E, 0x74}, {0x6C, 0x68}, {0x61, 0x67}, {0x66, 0x68}, {0x6C, 0x6A},
        {0x6E, 0x6D}, {0x67, 0x69}, {0x70, 0x67}, {0x6E, 0x6D}, {0x6C, 0x6F}, {0x6C, 0x68}, {0x6C, 0x6F}, {0x67, 0x69},
        {0x6C, 0x6A},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0x60, 0x6B}, {0x60, 0x6C}, {0x60, 0x6B}, {0x61, 0x6A}, {0x60, 0x69}, {0, 0}, {0x60, 0x6A}, {0x61, 0x69},
        {0x63, 0x6A}, {0x64, 0x6A}, {0x61, 0x66}, {0x66, 0x67}, {0x64, 0x6C}, {0x60, 0x69}, {0x64, 0x6C}, {0x64, 0x6A},
        {0x61, 0x69},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0x6D, 0x8C}, {0x75, 0x8C}, {0, 0}, {0x72, 0x8D}, {0x6A, 0x89}, {0, 0}, {0x73, 0x8C}, {0x69, 0x8C},
        {0x6E, 0x8D}, {0x71, 0x8D}, {0x70, 0x8D}, {0x72, 0x8D}, {0x74, 0x8E}, {0x6A, 0x89}, {0x74, 0x8E}, {0x71, 0x8D},
        {0x69, 0x8C},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0x72, 0x91}, {0x72, 0x91}, {0, 0}, {0x6E, 0x92}, {0x6F, 0x91}, {0, 0}, {0, 0}, {0x6E, 0x91},
        {0x71, 0x90}, {0x72, 0x8D}, {0x72, 0x90}, {0x73, 0x93}, {0x73, 0x90}, {0x6F, 0x91}, {0x73, 0x90}, {0x72, 0x8D},
        {0x6E, 0x91},
    }}},
};
const IndexedArray<std::array<std::array<int, 2>, 17>, BODY_TYPE_FIRST, BODY_TYPE_LAST> paperdoll_shoulder_second_coord = {  // dword_4E5270
    {BODY_TYPE_HUMAN_MALE, {{
        {0, 0}, {0x61, 0x67}, {0, 0}, {0x64, 0x69}, {0x64, 0x68}, {0, 0}, {0, 0}, {0x5E, 0x66},
        {0x5F, 0x69}, {0x55, 0x69}, {0x5F, 0x67}, {0x5F, 0x68}, {0x32, 0x69}, {0x64, 0x68}, {0x32, 0x69}, {0x55, 0x69},
        {0x5E, 0x66},
    }}},
    {BODY_TYPE_HUMAN_FEMALE, {{
        {0, 0}, {0, 0}, {0, 0}, {0x60, 0x6C}, {0x5E, 0x69}, {0, 0}, {0, 0}, {0x5D, 0x6A},
        {0x5B, 0x6A}, {0x5B, 0x6A}, {0x59, 0x69}, {0x56, 0x68}, {0x38, 0x6E}, {0x5E, 0x69}, {0x38, 0x6E}, {0x5B, 0x6A},
        {0x5D, 0x6A},
    }}},
    {BODY_TYPE_DWARF_MALE, {{
        {0, 0}, {0, 0}, {0, 0}, {0x72, 0x8D}, {0x62, 0x89}, {0, 0}, {0, 0}, {0x69, 0x8C},
        {0x5E, 0x8D}, {0x61, 0x8D}, {0x5F, 0x8D}, {0x60, 0x8D}, {0x2E, 0x8C}, {0x62, 0x89}, {0x2E, 0x8C}, {0x61, 0x8D},
        {0x69, 0x8C},
    }}},
    {BODY_TYPE_DWARF_FEMALE, {{
        {0, 0}, {0, 0}, {0, 0}, {0x72, 0x91}, {0x67, 0x8F}, {0, 0}, {0, 0}, {0, 0},
        {0x64, 0x93}, {0x65, 0x8C}, {0x65, 0x91}, {0x67, 0x91}, {0x36, 0x90}, {0x67, 0x8F}, {0x36, 0x90}, {0x65, 0x8C},
        {0x6E, 0x91},
    }}},
};

static constexpr std::array<const char *, 25> dlad_texnames_by_face = {
    "pc01lad", "pc02lad", "pc03lad", "pc04lad", "pc05lad", "pc06lad", "pc07lad",
    "pc08lad", "pc09lad", "pc10lad", "pc11lad", "pc12lad", "pc13lad", "pc14lad",
    "pc15lad", "pc16lad", "pc17lad", "pc18lad", "pc19lad", "pc20lad", "pc21lad",
    "pc22lad", "pc23lad", "pc24lad", "pc25lad"};
static constexpr std::array<const char *, 25> dlau_texnames_by_face = {
    "pc01lau", "pc02lau", "pc03lau", "pc04lau", "pc05lau", "pc06lau", "pc07lau",
    "pc08lau", "pc09lau", "pc10lau", "pc11lau", "pc12lau", "pc13lau", "pc14lau",
    "pc15lau", "pc16lau", "pc17lau", "pc18lau", "pc19lau", "pc20lau", "pc21lau",
    "pc22lau", "pc23lau", "pc24lau", "pc25lau"};
static constexpr std::array<const char *, 25> dbod_texnames_by_face = {
    "pc01bod", "pc02bod", "pc03bod", "pc04bod", "pc05bod", "pc06bod", "pc07bod",
    "pc08bod", "pc09bod", "pc10bod", "pc11bod", "pc12bod", "pc13bod", "pc14bod",
    "pc15bod", "pc16bod", "pc17bod", "pc18bod", "pc19bod", "pc20bod", "pc21bod",
    "pc22bod", "pc23bod", "pc24bod", "pc25bod"};
static constexpr std::array<const char *, 25> drh_texnames_by_face = {
    "pc01rh", "pc02rh", "pc03rh", "pc04rh", "pc05rh", "pc06rh", "pc07rh",
    "pc08rh", "pc09rh", "pc10rh", "pc11rh", "pc12rh", "pc13rh", "pc14rh",
    "pc15rh", "pc16rh", "pc17rh", "pc18rh", "pc19rh", "pc20rh", "pc21rh",
    "pc22rh", "pc23rh", "pc24rh", "pc25rh"};
static constexpr std::array<const char *, 25> dlh_texnames_by_face = {
    "pc01lh", "pc02lh", "pc03lh", "pc04lh", "pc05lh", "pc06lh", "pc07lh",
    "pc08lh", "pc09lh", "pc10lh", "pc11lh", "pc12lh", "pc13lh", "pc14lh",
    "pc15lh", "pc16lh", "pc17lh", "pc18lh", "pc19lh", "pc20lh", "pc21lh",
    "pc22lh", "pc23lh", "pc24lh", "pc25lh"};
static constexpr std::array<const char *, 25> dlhu_texnames_by_face = {
    "pc01lhu", "pc02lhu", "pc03lhu", "pc04lhu", "pc05lhu", "pc06lhu", "pc07lhu",
    "pc08lhu", "pc09lhu", "pc10lhu", "pc11lhu", "pc12lhu", "pc13lhu", "pc14lhu",
    "pc15lhu", "pc16lhu", "pc17lhu", "pc18lhu", "pc19lhu", "pc20lhu", "pc21lhu",
    "pc22lhu", "pc23lhu", "pc24lhu", "pc25lhu"};

std::shared_ptr<GraphicsImage> ui_character_skills_background;
std::shared_ptr<GraphicsImage> ui_character_awards_background;
std::shared_ptr<GraphicsImage> ui_character_stats_background;
std::shared_ptr<GraphicsImage> ui_character_inventory_background;
std::shared_ptr<GraphicsImage> ui_character_inventory_background_strip;
std::shared_ptr<GraphicsImage> ui_character_inventory_magnification_glass;
std::shared_ptr<GraphicsImage> ui_character_inventory_paperdoll_background;
std::shared_ptr<GraphicsImage> ui_character_inventory_paperdoll_rings_background;

std::array<std::shared_ptr<GraphicsImage>, 16> paperdoll_dbrds;

static constexpr Recti PAGE_HEADER_BOX(12, 9, 436, 18);
static constexpr Recti STATS_ATTRIBUTES_BOX(12, 38, 232, 136);
static constexpr Recti STATS_VITALS_BOX(12, 182, 232, 63);
static constexpr Recti STATS_CONDITION_BOX(12, 252, 232, 50);
static constexpr Recti STATS_LEVEL_BOX(255, 39, 193, 61);
static constexpr Recti STATS_COMBAT_BOX(255, 109, 193, 81);
static constexpr Recti STATS_RESISTANCES_BOX(255, 199, 193, 103);
static constexpr Recti SKILLS_LEFT_BOX(12, 38, 211, 264);
static constexpr Recti SKILLS_RIGHT_BOX(235, 38, 213, 264);
static constexpr Recti AWARDS_BOX(11, 39, 410, 263);
static constexpr int TEXT_INSET = 6; // From the left and right edges of a box to its text.
static constexpr int COMBAT_SPACING = 16; // Between the combat names and their values.
static constexpr int AWARD_SPACING = 8; // Between two awards.

static void setUpLabel(Label &label, GUIFont *font, LabelAlignment alignment, Sizei size) {
    label.setFont(font);
    label.setAlignment(alignment);
    label.setFixedWidth(size.w);
    label.setFixedHeight(size.h);
}

GUIWindow_CharacterRecord::GUIWindow_CharacterRecord(ScreenType screen) : GameScreenOverlay(WINDOW_CHARACTER_RECORD, CHARACTERS_ACTIVE) {
    gameTimer->setPaused(true);
    bRingsShownInCharScreen = false;
    CharacterUI_LoadPaperdollTextures();
    current_screen_type = screen;
    ui_character_skills_background = assets->getIcon("fr_skill");
    ui_character_awards_background = assets->getIcon("fr_award");
    ui_character_stats_background = assets->getIcon("fr_stats");
    ui_character_inventory_background_strip = assets->getIcon("fr_strip");

    _around.setMessage(UIMSG_InventoryLeftClick);
    viewArea().addChild(&_around, 0, 0);

    view().setSize({460, 344});

    setUpStatsPage();
    setUpSkillsPage();
    setUpAwardsPage();

    _inventory.setId("CharacterScreen_InventoryGrid");
    _inventory.setMessage(UIMSG_InventoryLeftClick);
    _inventory.setSize({460, 344});
    _inventory.setGridOrigin({6, 9});
    _inventory.setLook(INVENTORY_GRID_MARKED);
    view().addChild(&_inventory, {0, 0});

    struct Tab {
        Button *button;
        std::string_view id;
        int x;
        UIMessageType message;
        InputAction action;
        LstrId hint;
        int image;
        std::string_view checkedImage;
    };
    for (const Tab &tab : {Tab{&_statsTab, "CharacterScreen_Stats", 12, UIMSG_ClickStatsBtn, INPUT_ACTION_OPEN_STATS, LSTR_STATS, 9, "ib-cd1-d"},
                           Tab{&_skillsTab, "CharacterScreen_Skills", 102, UIMSG_ClickSkillsBtn, INPUT_ACTION_OPEN_SKILLS, LSTR_SKILLS, 7, "ib-cd2-d"},
                           Tab{&_inventoryTab, "CharacterScreen_Inventory", 192, UIMSG_ClickInventoryBtn, INPUT_ACTION_OPEN_INVENTORY, LSTR_INVENTORY, 5,
                               "ib-cd3-d"},
                           Tab{&_awardsTab, "CharacterScreen_Awards", 282, UIMSG_ClickAwardsBtn, INPUT_ACTION_OPEN_AWARDS, LSTR_AWARDS, 3, "ib-cd4-d"},
                           Tab{&_exit, "CharacterScreen_Exit", 371, UIMSG_Escape, INPUT_ACTION_INVALID, LSTR_EXIT_DIALOGUE, 1, {}}}) {
        tab.button->setId(std::string(tab.id));
        tab.button->setMessage(tab.message);
        tab.button->setAction(tab.action);
        tab.button->setHint(localization->str(tab.hint));
        tab.button->setPressedImage(paperdoll_dbrds[tab.image]);
        if (!tab.checkedImage.empty())
            tab.button->setCheckedImage(assets->getIcon(tab.checkedImage));
        view().addChild(tab.button, {tab.x, 308});
        addWidgetButton(tab.button);
    }
    for (Button *tab : {&_statsTab, &_skillsTab, &_inventoryTab, &_awardsTab})
        tab->setPressMode(BUTTON_PRESS_IF_ACCEPTED); // The Show*Tab() methods show them pressed.
    _exit.setPressMode(BUTTON_PRESS_AFTER_SHOWN);
    for (Button *button : std::initializer_list<Button *>{&_around, &_inventory})
        addWidgetButton(button);

    _doll.setId("CharacterScreen_Paperdoll");
    _doll.setMessage(UIMSG_ClickPaperdoll);
    _doll.setSize({164, 345});
    columnTop().addChild(&_doll, {8, 0});
    _detail.setMessage(UIMSG_ChangeDetaliz);
    _detail.setHint(localization->str(LSTR_DETAIL_TOGGLE));
    placeDetailButton();
    columnBottom();
    addWidgetButton(&_doll);
    addWidgetButton(&_detail);

    fillAwardsData();
}

GUIWindow_CharacterRecord::~GUIWindow_CharacterRecord() = default;

GUIWindow_CharacterRecord *characterRecord() {
    assert(pGUIWindow_CurrentMenu && pGUIWindow_CurrentMenu->eWindowType == WINDOW_CHARACTER_RECORD);
    return static_cast<GUIWindow_CharacterRecord *>(pGUIWindow_CurrentMenu.get());
}

void GUIWindow_CharacterRecord::setUpStatsPage() {
    _statsPage.setSize({460, 344});
    view().addChild(&_statsPage, {0, 0});
    GUIFont *font = assets->pFontArrus.get();
    int pitch = font->GetHeight() - 2;

    Sizei headerSize(PAGE_HEADER_BOX.w - 2 * TEXT_INSET, PAGE_HEADER_BOX.h);
    Pointi headerPosition(PAGE_HEADER_BOX.x + TEXT_INSET, PAGE_HEADER_BOX.y);
    setUpLabel(_statsTitle, font, LABEL_ALIGN_LEFT, headerSize);
    setUpLabel(_statsSkillPoints, font, LABEL_ALIGN_RIGHT, headerSize);
    _statsPage.addChild(&_statsTitle, headerPosition);
    _statsPage.addChild(&_statsSkillPoints, headerPosition);

    // Each box is a grid of rows on the font's pitch, centered between two rows that stretch. The values, the slashes
    // and the maximums are in columns as wide as their widest text, so that the slashes line up.
    auto setUpGrid = [&](GridPanel &grid, const Recti &box, int rows) {
        grid.layoutBox().setMargins({TEXT_INSET, 0, TEXT_INSET, 0});
        grid.grid().setRow(0, {.stretch = 1});
        grid.grid().setRow(rows + 1, {.stretch = 1});
        _statsPage.addChild(&grid, box);
    };
    auto setUpRows = [&](GridPanel &grid, const Recti &box, std::span<StatRow> rows) {
        setUpGrid(grid, box, rows.size());
        grid.grid().setColumn(0, {.stretch = 1});
        for (int i = 0; i < rows.size(); i++) {
            StatRow &row = rows[i];
            for (Label *label : {&row.name, &row.value, &row.slash, &row.maximum, &row.wide}) {
                label->setFont(font);
                label->setFixedHeight(pitch);
            }
            row.value.setAlignment(LABEL_ALIGN_RIGHT);
            row.wide.setAlignment(LABEL_ALIGN_RIGHT);
            grid.addChild(&row.name, i + 1, 0);
            grid.addChild(&row.value, i + 1, 1);
            grid.addChild(&row.slash, i + 1, 2);
            grid.addChild(&row.maximum, i + 1, 3);
            grid.addChild(&row.wide, i + 1, 0, 1, 4);
        }
    };
    setUpRows(_attributesGrid, STATS_ATTRIBUTES_BOX, _attributes);
    setUpRows(_vitalsGrid, STATS_VITALS_BOX, _vitals);
    setUpRows(_levelGrid, STATS_LEVEL_BOX, _level);
    setUpRows(_resistancesGrid, STATS_RESISTANCES_BOX, _resistances);

    // The combat values aren't pairs, they start after the longest name.
    setUpGrid(_combatGrid, STATS_COMBAT_BOX, _combat.size());
    _combatGrid.grid().setColumn(1, {.stretch = 1});
    _combatGrid.grid().setColumnSpacing(COMBAT_SPACING);
    for (int i = 0; i < _combat.size(); i++) {
        for (Label *label : {&_combat[i].name, &_combat[i].value}) {
            label->setFont(font);
            label->setFixedHeight(pitch);
        }
        _combatGrid.addChild(&_combat[i].name, i + 1, 0);
        _combatGrid.addChild(&_combat[i].value, i + 1, 1);
    }

    setUpGrid(_conditionGrid, STATS_CONDITION_BOX, 2);
    for (Label *label : {&_condition, &_quickSpell}) {
        setUpLabel(*label, font, LABEL_ALIGN_LEFT, {STATS_CONDITION_BOX.w - 2 * TEXT_INSET, pitch});
        label->setTruncated(true);
    }
    _conditionGrid.addChild(&_condition, 1, 0);
    _conditionGrid.addChild(&_quickSpell, 2, 0);
}

void GUIWindow_CharacterRecord::setUpSkillsPage() {
    _skillsPage.setSize({460, 344});
    view().addChild(&_skillsPage, {0, 0});
    GUIFont *font = assets->pFontArrus.get();

    Sizei headerSize(PAGE_HEADER_BOX.w - 2 * TEXT_INSET, PAGE_HEADER_BOX.h);
    Pointi headerPosition(PAGE_HEADER_BOX.x + TEXT_INSET, PAGE_HEADER_BOX.y);
    setUpLabel(_skillsTitle, font, LABEL_ALIGN_LEFT, headerSize);
    setUpLabel(_skillsSkillPoints, font, LABEL_ALIGN_RIGHT, headerSize);
    _skillsPage.addChild(&_skillsTitle, headerPosition);
    _skillsPage.addChild(&_skillsSkillPoints, headerPosition);

    std::array<LstrId, 4> groupNames = {LSTR_WEAPONS, LSTR_MAGIC, LSTR_ARMOR, LSTR_MISC};
    for (int i = 0; i < 4; i++) {
        const Recti &box = i < 2 ? SKILLS_LEFT_BOX : SKILLS_RIGHT_BOX;
        Sizei size(box.w - 2 * TEXT_INSET, font->GetHeight());
        setUpLabel(_skillGroupNames[i], font, LABEL_ALIGN_LEFT, size);
        setUpLabel(_skillGroupLevels[i], font, LABEL_ALIGN_RIGHT, size);
        setUpLabel(_noSkills[i], assets->pFontLucida.get(), LABEL_ALIGN_LEFT, {size.w, assets->pFontLucida->GetHeight()});
        _skillGroupNames[i].setColor(ui_character_header_text_color);
        _skillGroupLevels[i].setColor(ui_character_header_text_color);
        _skillGroupNames[i].setText(std::string(localization->str(groupNames[i])));
        _skillGroupLevels[i].setText(std::string(localization->str(LSTR_LEVEL)));
        _noSkills[i].setText(std::string(localization->str(LSTR_NONE)));
        for (Label *label : {&_skillGroupNames[i], &_skillGroupLevels[i], &_noSkills[i]})
            _skillsPage.addChild(label, {box.x + TEXT_INSET, box.y}); // Moved to their rows with the skills.
    }
}

void GUIWindow_CharacterRecord::setUpAwardsPage() {
    _awardsPage.setSize({460, 344});
    view().addChild(&_awardsPage, {0, 0});
    setUpLabel(_awardsTitle, assets->pFontArrus.get(), LABEL_ALIGN_LEFT, {PAGE_HEADER_BOX.w - 2 * TEXT_INSET, PAGE_HEADER_BOX.h});
    _awardsPage.addChild(&_awardsTitle, {PAGE_HEADER_BOX.x + TEXT_INSET, PAGE_HEADER_BOX.y});

    // The arrows win the rows they share with the scroll bar.
    _awardsScroll.setId("CharacterScreen_AwardsScroll");
    _awardsScroll.setMessage(UIMSG_ClickAwardScrollBar);
    _awardsScroll.setSize({16, 232});
    _awardsScroll.setKnob(assets->getIcon("con_x"), {-1, 3}, 211);
    _awardsPage.addChild(&_awardsScroll, {432, 54});
    _awardsUp.setMessage(UIMSG_ClickAwardsUpBtn);
    _awardsUp.setSize(ui_ar_up_up->size());
    _awardsUp.setPressedImage(ui_ar_up_dn);
    _awardsPage.addChild(&_awardsUp, {430, 38});
    _awardsDown.setMessage(UIMSG_ClickAwardsDownBtn);
    _awardsDown.setSize(ui_ar_dn_up->size());
    _awardsDown.setPressedImage(ui_ar_dn_dn);
    _awardsPage.addChild(&_awardsDown, {430, 284});
    for (Button *button : std::initializer_list<Button *>{&_awardsUp, &_awardsDown, &_awardsScroll})
        addWidgetButton(button);
}

void GUIWindow_CharacterRecord::placeDetailButton() {
    if (_detail.parent())
        _detail.parent()->removeChild(&_detail);
    if (bRingsShownInCharScreen) {
        _detail.setImage(ui_exit_cancel_button_background); // The Close bar of the ring view.
        _detail.setSize(ui_exit_cancel_button_background->size());
        columnBottom().addChild(&_detail, {3, 93}); // Over the four buttons of the right column, at (471, 445) in vanilla coordinates.
    } else {
        _detail.setImage(nullptr);
        _detail.setSize({30, 30});
        columnTop().addChild(&_detail, {132, 300});
    }
}

Pointi GUIWindow_CharacterRecord::paperdollOffset() {
    return columnTop().rect().topLeft() - Pointi(468, 0);
}

void GUIWindow_CharacterRecord::Update() {
    if (!pParty->hasActiveCharacter())
        return;
    Character *player = &pParty->activeCharacter();
    WindowType page = current_character_screen_window;

    // The stats and inventory pages take the clicks around the page, the others have buttons there.
    _around.setEnabled(page == WINDOW_CHARACTER_STATS || page == WINDOW_CHARACTER_INVENTORY);
    _inventory.setVisible(page == WINDOW_CHARACTER_INVENTORY);
    _statsPage.setVisible(page == WINDOW_CHARACTER_STATS);
    _skillsPage.setVisible(page == WINDOW_CHARACTER_SKILLS);
    _awardsPage.setVisible(page == WINDOW_CHARACTER_AWARDS);
    _statsTab.setChecked(page == WINDOW_CHARACTER_STATS);
    _skillsTab.setChecked(page == WINDOW_CHARACTER_SKILLS);
    _inventoryTab.setChecked(page == WINDOW_CHARACTER_INVENTORY);
    _awardsTab.setChecked(page == WINDOW_CHARACTER_AWARDS);

    switch (page) {
    case WINDOW_CHARACTER_STATS:
        view().setBackground(ui_character_stats_background);
        updateStatsPage(*player);
        break;
    case WINDOW_CHARACTER_SKILLS:
        view().setBackground(ui_character_skills_background);
        updateSkillsPage(*player);
        break;
    case WINDOW_CHARACTER_AWARDS:
        view().setBackground(ui_character_awards_background);
        updateAwardsPage();
        break;
    case WINDOW_CHARACTER_INVENTORY:
        view().setBackground(ui_character_inventory_background);
        _inventory.setInventory(&player->inventory);
        break;
    default:
        assert(false);
        break;
    }
    if (page != WINDOW_CHARACTER_SKILLS)
        releaseSkillRows();

    if (bRingsShownInCharScreen) {
        CharacterUI_DrawPaperdollWithRingOverlay(player, paperdollOffset());
    } else {
        CharacterUI_DrawPaperdoll(player, paperdollOffset());
    }
    gameScreen()->paintColumnFrame(); // The paperdoll shows through the window of the frame.

    GameScreenOverlay::Update();
}

void GUIWindow_CharacterRecord::ShowStatsTab() {
    current_character_screen_window = WINDOW_CHARACTER_STATS;
    _statsTab.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
}

void GUIWindow_CharacterRecord::ShowSkillsTab() {
    current_character_screen_window = WINDOW_CHARACTER_SKILLS;
    _skillsTab.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
}

void GUIWindow_CharacterRecord::ShowInventoryTab() {
    current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
    _inventoryTab.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
}

void GUIWindow_CharacterRecord::ShowAwardsTab() {
    current_character_screen_window = WINDOW_CHARACTER_AWARDS;
    _awardsTab.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    fillAwardsData();
}

void GUIWindow_CharacterRecord::ToggleRingsOverlay() {
    bRingsShownInCharScreen ^= 1;
    placeDetailButton();
}

std::unique_ptr<TargetedSpellUI> CastSpellInfo::GetCastSpellInInventoryWindow() {
    gameTimer->setPaused(true);
    bRingsShownInCharScreen = 0;
    CharacterUI_LoadPaperdollTextures();
    current_screen_type = SCREEN_CASTING;
    std::unique_ptr<TargetedSpellUI> CS_inventory_window = std::make_unique<GUIWindow_Inventory_CastSpell>(Pointi(0, 0), render->GetRenderDimensions(), this, "");
    pCharacterScreen_ExitBtn = CS_inventory_window->CreateButton({394, 318}, {75, 33}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ClickExitCharacterWindowBtn, 0, INPUT_ACTION_INVALID, localization->str(LSTR_EXIT_DIALOGUE),
        {{paperdoll_dbrds[2], paperdoll_dbrds[1]}});
    CS_inventory_window->CreateButton({0, 0}, {0x1DCu, 0x159u}, BUTTON_TYPE_NORMAL, 122, UIMSG_InventoryLeftClick, 0);
    pCharacterScreen_DollBtn = CS_inventory_window->CreateButton({0x1DCu, 0}, {0xA4u, 0x159u}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickPaperdoll, 0);

    CS_inventory_window->CreateCharacterButtons();

    return CS_inventory_window;
}

std::string GUIWindow_CharacterRecord::getAchievedAwardsString(int idx) {
    std::string str;

    // TODO(captainurist): fmt can throw
    switch (_achievedAwardsList[idx]) {
    case AWARD_ARENA_PAGE_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArenaWins[ARENA_LEVEL_PAGE]);
        break;
    case AWARD_ARENA_SQUIRE_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArenaWins[ARENA_LEVEL_SQUIRE]);
        break;
    case AWARD_ARENA_KNIGHT_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArenaWins[ARENA_LEVEL_KNIGHT]);
        break;
    case AWARD_ARENA_LORD_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArenaWins[ARENA_LEVEL_LORD]);
        break;
    case AWARD_ARCOMAGE_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArcomageWins);
        break;
    case AWARD_ARCOMAGE_LOSES:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArcomageLoses);
        break;
    case AWARD_DEATHS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumDeaths);
        break;
    case AWARD_BOUNTIES_COLLECTED:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumBountiesCollected);
        break;
    case AWARD_FINE:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uFine);
        break;
    case AWARD_PRISON_TERMS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumPrisonTerms);
        break;
    default:
        break;
    }

    if (str.empty())
        str = std::string(pAwards[_achievedAwardsList[idx]].pText);

    return str;
}

void GUIWindow_CharacterRecord::clickAwardsUp() {
    if (_startAwardElem)
        _startAwardElem--;
}

void GUIWindow_CharacterRecord::clickAwardsDown() {
    if (_startAwardElem < _awardsScroll.maximum())
        _startAwardElem++;
}

void GUIWindow_CharacterRecord::clickAwardsScroll(int position) {
    _startAwardElem = std::clamp(position, 0, _awardsScroll.maximum());
}

//----- (0041A2C1) --------------------------------------------------------
int GetSizeInInventorySlots(int uNumPixels) {
    if (uNumPixels < 14)
        uNumPixels = 14;

    return ((uNumPixels - 14) >> 5) + 1;
}

//----- (0041A556) --------------------------------------------------------
void draw_leather(Pointi offset) {
    render->DrawQuad2D(ui_leather_mm7, offset + Pointi(8, 8));
}

//----- (0043CC7C) --------------------------------------------------------
void CharacterUI_DrawPaperdoll(Character *player, Pointi offset) {
    int index;
    int item_X;
    int item_Y;

    bool isDwarf = player->GetRace() == RACE_DWARF;
    BodyType bodyType = player->bodyType();

    int uPlayerID = pParty->getCharacterIdInParty(player);

    equipmentHitMap.clear();
    render->ResetUIClipRect();
    render->DrawQuad2D(ui_character_inventory_paperdoll_background, offset + Pointi(467, 0));

    InventoryEntry itemMainHand = player->inventory.entry(ITEM_SLOT_MAIN_HAND);
    InventoryEntry itemOffHand = player->inventory.entry(ITEM_SLOT_OFF_HAND);
    bool bTwoHandedGrip = itemMainHand && (itemMainHand->type() == ITEM_TYPE_TWO_HANDED || itemMainHand->skill() == SKILL_SPEAR && !itemOffHand);

    // Aqua-Lung
    if (player->hasUnderwaterSuitEquipped()) {
        // TODO(captainurist): need to also z-draw arms and wrists.
        render->DrawQuad2D(paperdoll_dbods[uPlayerID], offset + Pointi(pPaperdoll_BodyX, pPaperdoll_BodyY));
        if (!bRingsShownInCharScreen)
            equipmentHitMap.add({pPaperdoll_BodyX, pPaperdoll_BodyY}, paperdoll_dbods[uPlayerID], player->inventory.entry(ITEM_SLOT_ARMOUR).index());

        // hands aren't in two handed grip pose
        if (!bTwoHandedGrip) {
            item_X = pPaperdoll_BodyX + pPaperdoll_LeftHand[bodyType][0];
            item_Y = pPaperdoll_BodyY + pPaperdoll_LeftHand[bodyType][1];

            render->DrawQuad2D(paperdoll_dlads[uPlayerID], offset + Pointi(item_X, item_Y));
        }

        // main hand's item
        if (itemMainHand) {
            item_X = pPaperdoll_BodyX + paperdoll_Weapon[bodyType][1][0] - pItemTable->items[itemMainHand->itemId].paperdollAnchorOffset.x;
            item_Y = pPaperdoll_BodyY + paperdoll_Weapon[bodyType][1][1] - pItemTable->items[itemMainHand->itemId].paperdollAnchorOffset.y;

            std::shared_ptr<GraphicsImage> texture;
            if (itemMainHand->itemId == ITEM_BLASTER)
                texture = assets->getIcon("item64v1");

            CharacterUI_DrawItem(offset, item_X, item_Y, itemMainHand.get(), itemMainHand.index(), texture, !bRingsShownInCharScreen);
        }
    } else {
        // bow
        if (InventoryEntry bow = player->inventory.entry(ITEM_SLOT_BOW)) {
            item_X = pPaperdoll_BodyX + paperdoll_Weapon[bodyType][2][0] - pItemTable->items[bow->itemId].paperdollAnchorOffset.x;
            item_Y = pPaperdoll_BodyY + paperdoll_Weapon[bodyType][2][1] - pItemTable->items[bow->itemId].paperdollAnchorOffset.y;

            CharacterUI_DrawItem(offset, item_X, item_Y, bow.get(), bow.index(), nullptr, !bRingsShownInCharScreen);
        }

        // cloak
        if (InventoryEntry cloak = player->inventory.entry(ITEM_SLOT_CLOAK)) {
            index = valueOr(paperdoll_cloak_indexByType, cloak->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Cloak[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Cloak[bodyType][index][1];

                std::shared_ptr<GraphicsImage> texture = paperdoll_cloak_texture[bodyType][index];
                CharacterUI_DrawItem(offset, item_X, item_Y, cloak.get(), cloak.index(), texture, !bRingsShownInCharScreen);
            }
        }

        // paperdoll
        render->DrawQuad2D(paperdoll_dbods[uPlayerID], offset + Pointi(pPaperdoll_BodyX, pPaperdoll_BodyY));

        // armor
        if (InventoryEntry armor = player->inventory.entry(ITEM_SLOT_ARMOUR)) {
            index = valueOr(paperdoll_armor_indexByType, armor->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Armor_Coord[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Armor_Coord[bodyType][index][1];

                std::shared_ptr<GraphicsImage> texture = paperdoll_armor_texture[bodyType][index][0];
                CharacterUI_DrawItem(offset, item_X, item_Y, armor.get(), armor.index(), texture, !bRingsShownInCharScreen);
            }
        }

        // boots
        if (InventoryEntry boots = player->inventory.entry(ITEM_SLOT_BOOTS)) {
            index = valueOr(paperdoll_boots_indexByType, boots->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Boot[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Boot[bodyType][index][1];

                std::shared_ptr<GraphicsImage> texture;
                if (boots->itemId == ITEM_ARTIFACT_HERMES_SANDALS) {
                    texture = paperdoll_flying_feet[player->uCurrentFace];
                } else {
                    texture = paperdoll_boots_texture[bodyType][index];
                }

                CharacterUI_DrawItem(offset, item_X, item_Y, boots.get(), boots.index(), texture, !bRingsShownInCharScreen);
            }
        }

        // offhand depending on grip
        if (!bTwoHandedGrip) {
            item_X = pPaperdoll_BodyX + pPaperdoll_LeftHand[bodyType][0];
            item_Y = pPaperdoll_BodyY + pPaperdoll_LeftHand[bodyType][1];
            render->DrawQuad2D(paperdoll_dlads[uPlayerID], offset + Pointi(item_X, item_Y));
        } else {
            item_X = pPaperdoll_BodyX + pPaperdoll_SecondLeftHand[bodyType][0];
            item_Y = pPaperdoll_BodyY + pPaperdoll_SecondLeftHand[bodyType][1];
            render->DrawQuad2D(paperdoll_dlaus[uPlayerID], offset + Pointi(item_X, item_Y));
        }

        // belt
        if (InventoryEntry belt = player->inventory.entry(ITEM_SLOT_BELT)) {
            index = valueOr(paperdoll_belt_indexByType, belt->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Belt[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Belt[bodyType][index][1];
                std::shared_ptr<GraphicsImage> texture;
                if (index == 5) { // Titan's Belt has dwarf textures.
                    texture = paperdoll_belt_texture[bodyType][index];
                } else {
                    texture = paperdoll_belt_texture[humanBodyType(bodyType)][index];
                }

                CharacterUI_DrawItem(offset, item_X, item_Y, belt.get(), belt.index(), texture, !bRingsShownInCharScreen);
            }
        }

        // armor's shoulders
        if (InventoryEntry armor = player->inventory.entry(ITEM_SLOT_ARMOUR)) {
            index = valueOr(paperdoll_armor_indexByType, armor->itemId, -1);
            if (index != -1) {
                std::shared_ptr<GraphicsImage> texture;
                // Some armors doesn't have sleeves so use normal one for two-handed or none if it also unavailable
                if (bTwoHandedGrip && paperdoll_shoulder_second_coord[bodyType][index][0]) {
                    item_X = pPaperdoll_BodyX + paperdoll_shoulder_second_coord[bodyType][index][0];
                    item_Y = pPaperdoll_BodyY + paperdoll_shoulder_second_coord[bodyType][index][1];

                    texture = paperdoll_armor_texture[bodyType][index][2];
                } else if (paperdoll_shoulder_coord[bodyType][index][0]) {
                    item_X = pPaperdoll_BodyX + paperdoll_shoulder_coord[bodyType][index][0];
                    item_Y = pPaperdoll_BodyY + paperdoll_shoulder_coord[bodyType][index][1];

                    texture = paperdoll_armor_texture[bodyType][index][1];
                }

                if (texture)
                    CharacterUI_DrawItem(offset, item_X, item_Y, armor.get(), armor.index(), texture, !bRingsShownInCharScreen);
            }
        }

        // cloak's collar
        if (InventoryEntry cloak = player->inventory.entry(ITEM_SLOT_CLOAK)) {
            index = valueOr(paperdoll_cloak_indexByType, cloak->itemId, -1);
            if (index != -1) {
                // leather cloak has no collar
                if (paperdoll_CloakCollar[bodyType][index][0]) {
                    item_X = pPaperdoll_BodyX + paperdoll_CloakCollar[bodyType][index][0];
                    item_Y = pPaperdoll_BodyY + paperdoll_CloakCollar[bodyType][index][1];

                    std::shared_ptr<GraphicsImage> texture = paperdoll_cloak_collar_texture[bodyType][index];
                    CharacterUI_DrawItem(offset, item_X, item_Y, cloak.get(), cloak.index(), texture, !bRingsShownInCharScreen);
                }
            }
        }

        // beard
        if ((player->uCurrentFace == 12 || player->uCurrentFace == 13) && paperdoll_dbrds[player->uCurrentFace]) {
            item_X = pPaperdoll_BodyX + pPaperdoll_Beards[2 * player->uCurrentFace - 24];
            item_Y = pPaperdoll_BodyY + pPaperdoll_Beards[2 * player->uCurrentFace - 23];

            render->DrawQuad2D(paperdoll_dbrds[player->uCurrentFace], offset + Pointi(item_X, item_Y));
        }

        // helm
        if (InventoryEntry helm = player->inventory.entry(ITEM_SLOT_HELMET)) {
            index = valueOr(paperdoll_helm_indexByType, helm->itemId, -1);
            if (index != -1) {
                item_X = pPaperdoll_BodyX + paperdoll_Helm[bodyType][index][0];
                item_Y = pPaperdoll_BodyY + paperdoll_Helm[bodyType][index][1];

                std::shared_ptr<GraphicsImage> texture;
                if (!isDwarf || helm->itemId != ITEM_PHYNAXIAN_HELM) {
                    texture = paperdoll_helm_texture[humanBodyType(bodyType)][index];
                } else {
                    texture = paperdoll_dbrds[11];
                }

                CharacterUI_DrawItem(offset, item_X, item_Y, helm.get(), helm.index(), texture, !bRingsShownInCharScreen);
            }
        }

        // main hand's item
        if (itemMainHand) {
            item_X = pPaperdoll_BodyX + paperdoll_Weapon[bodyType][1][0] - pItemTable->items[itemMainHand->itemId].paperdollAnchorOffset.x;
            item_Y = pPaperdoll_BodyY + paperdoll_Weapon[bodyType][1][1] - pItemTable->items[itemMainHand->itemId].paperdollAnchorOffset.y;

            std::shared_ptr<GraphicsImage> texture;
            if (itemMainHand->itemId == ITEM_BLASTER)
                texture = assets->getIcon("item64v1");

            CharacterUI_DrawItem(offset, item_X, item_Y, itemMainHand.get(), itemMainHand.index(), texture, !bRingsShownInCharScreen);
        }

        // offhand's item
        if (itemOffHand) {
            item_X = pPaperdoll_BodyX + paperdoll_Weapon[bodyType][0][0] - pItemTable->items[itemOffHand->itemId].paperdollAnchorOffset.x;
            item_Y = pPaperdoll_BodyY + paperdoll_Weapon[bodyType][0][1] - pItemTable->items[itemOffHand->itemId].paperdollAnchorOffset.y;

            /*
             * MM6 artifacts.
             * These cases should never execute in MM7 as we have spell books in these positions.
             * Also MM6 doesn't have variable size paperdoll's so cordinates need to account pPaperdoll_BodyX/Y.
             */
            if (itemOffHand->skill() == SKILL_DAGGER || itemOffHand->skill() == SKILL_SWORD) {
                switch (itemOffHand->itemId) {
                    case ITEM_SPELLBOOK_TORCH_LIGHT: // Mordred
                        item_X = 596;
                        item_Y = 86;
                        assert(false);
                        break;
                    case ITEM_SPELLBOOK_FIRE_AURA: // Excalibur
                        item_X = 596;
                        item_Y = 28;
                        assert(false);
                        break;
                    case ITEM_SPELLBOOK_JUMP: // Hades
                        item_X = 595;
                        item_Y = 33;
                        assert(false);
                        break;
                    default:
                        break;
                }
            }

            CharacterUI_DrawItem(offset, item_X, item_Y, itemOffHand.get(), itemOffHand.index(), nullptr, !bRingsShownInCharScreen);
        }
    }

    // mainhand's wrist
    {
        item_X = pPaperdoll_BodyX + pPaperdoll_RightHand[bodyType][0];
        item_Y = pPaperdoll_BodyY + pPaperdoll_RightHand[bodyType][1];

        render->DrawQuad2D(paperdoll_drhs[uPlayerID], offset + Pointi(item_X, item_Y));
    }

    // offhand's wrist
    if (bTwoHandedGrip) {
        item_X = pPaperdoll_BodyX + pPaperdoll_SecondLeftHand[bodyType][0];
        item_Y = pPaperdoll_BodyY + pPaperdoll_SecondLeftHand[bodyType][1];

        render->DrawQuad2D(paperdoll_dlhus[uPlayerID], offset + Pointi(item_X, item_Y));
    } else if (!itemOffHand || itemOffHand && !itemOffHand->isShield()) {
        item_X = pPaperdoll_BodyX + pPaperdollLeftEmptyHand[bodyType][0];
        item_Y = pPaperdoll_BodyY + pPaperdollLeftEmptyHand[bodyType][1];
        render->DrawQuad2D(paperdoll_dlhs[uPlayerID], offset + Pointi(item_X, item_Y));
    }

    // magnifying glass
    if (!bRingsShownInCharScreen)
        render->DrawQuad2D(ui_character_inventory_magnification_glass, offset + Pointi(603, 299));

    render->DrawQuad2D(game_ui_right_panel_frame, offset + Pointi(468, 0));
}

//----- (0041A2D1) --------------------------------------------------------
void CharacterUI_InventoryTab_Draw(Character *player, bool coverStrip, Pointi offset) {
    render->DrawQuad2D(ui_character_inventory_background, offset + Pointi(8, 8));

    if (coverStrip) {
        ui_character_inventory_background_strip = assets->getIcon("fr_strip");
        render->DrawQuad2D(ui_character_inventory_background_strip, offset + Pointi(8, 305));
    }

    render->SetUIClipRect(Recti(offset + Pointi(14, 17), Sizei(32 * 14, 32 * 9)));
    CharacterUI_DrawPickedItemUnderlay({14, 17}, offset);
    render->ResetUIClipRect();

    for (InventoryEntry entry : player->inventory.entries()) {
        if (entry.zone() != INVENTORY_ZONE_GRID)
            continue;

        Pointi cellPos = mapFromInventoryGrid(entry.geometry().topLeft(), Pointi(14, 17));

        std::shared_ptr<GraphicsImage> pTexture = assets->getIcon(entry->GetIconName());

        signed int X_offset = itemOffset(pTexture->width());
        signed int Y_offset = itemOffset(pTexture->height());
        CharacterUI_DrawItem(offset, cellPos.x + X_offset, cellPos.y + Y_offset, entry.get(), coverStrip);
    }
}

void CharacterUI_DrawPickedItemUnderlay(Vec2i gridOffset, Pointi offset) {
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        // draw shadow of position
        Pointi mousePos = GameUI_LegacyPoint(mouse->position());
        Pointi mouseOffset = mouse->pickedItemOffset;

        // this is a correction so that the shadow is drawn in the same place as the item
        // in the inventory grid, and that it is not drawn centered on the mouse cursor
        Pointi inventoryPos = mapToInventoryGrid(
            Pointi(mousePos.x + mouseOffset.x, mousePos.y + mouseOffset.y),
            gridOffset, &pParty->pPickedItem
        );
        Sizei itemSize = pParty->pPickedItem.inventorySize();

        render->FillRect(Recti(offset.x + inventoryPos.x * 32 + gridOffset.x, offset.y + inventoryPos.y * 32 + gridOffset.y, itemSize.w * 32, itemSize.h * 32), Color(96, 96, 96, 128));
    }
}

static void CharacterUI_DrawItem(Pointi offset, int x, int y, Item *item, int id, Ptr<GraphicsImage> item_texture, bool doZDraw) {
    if (!item_texture)
        item_texture = assets->getIcon(item->GetIconName());

    // TODO(captainurist): after my changes id==0 is a valid item id
    drawInventoryItem(offset + Pointi(x, y), item, item_texture, engine->config->gameplay.ShowUndentifiedItem.value() || id);

    if (doZDraw)
        equipmentHitMap.add({x, y}, item_texture, id);
}

//----- (0043E825) --------------------------------------------------------
void CharacterUI_DrawPaperdollWithRingOverlay(Character *player, Pointi offset) {
    CharacterUI_DrawPaperdoll(player, offset);

    render->DrawQuad2D(ui_character_inventory_paperdoll_rings_background, offset + Pointi(473, 0));
    render->DrawQuad2D(game_ui_right_panel_frame, offset + Pointi(468, 0));

    for (unsigned i = 0; i < 6; ++i) {
        InventoryEntry entry = player->inventory.entry(ringSlot(i));
        if (!entry)
            continue;

        static constexpr int pPaperdollRingsX[6] = {0x1EA, 0x21A, 0x248, 0x1EA, 0x21A, 0x248};
        static constexpr int pPaperdollRingsY[6] = {0x0CA, 0x0CA, 0x0CA, 0x0FA, 0x0FA, 0x0FA};

        CharacterUI_DrawItem(
            offset, pPaperdollRingsX[i], pPaperdollRingsY[i],
            entry.get(),
            entry.index());
    }
    if (InventoryEntry entry = player->inventory.entry(ITEM_SLOT_AMULET))
        CharacterUI_DrawItem(offset, 493, 91, entry.get(), entry.index());
    if (InventoryEntry entry = player->inventory.entry(ITEM_SLOT_GAUNTLETS))
        CharacterUI_DrawItem(offset, 586, 88, entry.get(), entry.index());
}

//----- (0043BCA7) --------------------------------------------------------
void CharacterUI_LoadPaperdollTextures() {
    ui_character_inventory_magnification_glass = assets->getIcon("MAGNIF-B");
    ui_character_inventory_paperdoll_background = assets->getIcon("BACKDOLL");
    ui_character_inventory_paperdoll_rings_background = assets->getIcon("BACKHAND");

    for (int i = 0; i < pParty->pCharacters.size(); ++i) {
        if (pParty->pCharacters[i].hasUnderwaterSuitEquipped()) {
            WetsuitOn(i);
        } else {
            WetsuitOff(i);
        }
    }

    ui_ar_up_up = assets->getIcon("ar_up_up");
    ui_ar_up_dn = assets->getIcon("ar_up_dn");
    ui_ar_dn_up = assets->getIcon("ar_dn_up");
    ui_ar_dn_dn = assets->getIcon("ar_dn_dn");

    paperdoll_dbrds[9] = assets->getIcon("ib-cd1-d");
    paperdoll_dbrds[7] = assets->getIcon("ib-cd2-d");
    paperdoll_dbrds[5] = assets->getIcon("ib-cd3-d");
    paperdoll_dbrds[3] = assets->getIcon("ib-cd4-d");
    paperdoll_dbrds[1] = assets->getIcon("ib-cd5-d");

    auto loadTexture = [&](const auto &map, int itemIndex, BodyType bodyType, int shoulderIndex) {
        std::string name = GetItemTextureFilename(*valuePtr(map, itemIndex), std::to_underlying(bodyType), shoulderIndex);
        return assets->getIcon(name);
    };

    for (BodyType bodyType : {BODY_TYPE_HUMAN_MALE, BODY_TYPE_HUMAN_FEMALE}) {
        for (unsigned j : {0, 1, 2, 3, 4, 6}) // Belt
            paperdoll_belt_texture[bodyType][j] = loadTexture(paperdoll_belt_typeByIndex, j, bodyType, 0);

        // TODO(captainurist): MM7 ships distinct dwarf helm textures that are never loaded: item091v3, item240v3,
        //                     item344v3 and item344v4. And item092v3, loaded for dwarves below, is a copy of item092v1.
        //                     Check whether dwarves should use the dwarf variants.
        for (unsigned j = 0; j < 16; ++j)  // Helm
            paperdoll_helm_texture[bodyType][j] = loadTexture(paperdoll_helm_typeByIndex, j, bodyType, 0);

        if (IsDwarfPresentInParty(true))
            paperdoll_dbrds[11] = assets->getIcon("item092v3");
    }

    for (BodyType bodyType : allBodyTypes()) {
        if (isBodyTypeInParty(bodyType)) {
            paperdoll_belt_texture[bodyType][5] = loadTexture(paperdoll_belt_typeByIndex, 5, bodyType, 0);  // Titan's Belt

            for (int armorIndex = 0; armorIndex < 17; ++armorIndex) {
                paperdoll_armor_texture[bodyType][armorIndex][0] = loadTexture(paperdoll_armor_typeByIndex, armorIndex, bodyType, 0);  // armor
                paperdoll_armor_texture[bodyType][armorIndex][1] = loadTexture(paperdoll_armor_typeByIndex, armorIndex, bodyType, 1);  // shoulder 1
                paperdoll_armor_texture[bodyType][armorIndex][2] = loadTexture(paperdoll_armor_typeByIndex, armorIndex, bodyType, 2);  // shoulder 2
            }

            for (int bootsIndex = 0; bootsIndex < 6; ++bootsIndex)
                paperdoll_boots_texture[bodyType][bootsIndex] = loadTexture(paperdoll_boots_typeByIndex, bootsIndex, bodyType, 0);

            for (int cloakIndex = 0; cloakIndex < 10; ++cloakIndex) {
                paperdoll_cloak_texture[bodyType][cloakIndex] = loadTexture(paperdoll_cloak_typeByIndex, cloakIndex, bodyType, 0);
                paperdoll_cloak_collar_texture[bodyType][cloakIndex] = loadTexture(paperdoll_cloak_typeByIndex, cloakIndex, bodyType, 1);
            }
        }
    }
}

static std::string skillUpHint(Skill skill) {
    const Character &character = pParty->activeCharacter();
    int level = character.getSkillValue(skill).level();
    int requiredSkillPoints = level + 1;
    if (skills_max_level[skill] <= level)
        return std::string(localization->str(LSTR_YOU_HAVE_ALREADY_MASTERED_THIS_SKILL));
    if (character.uSkillPoints < requiredSkillPoints)
        return localization->format(LSTR_YOU_NEED_D_MORE_SKILL_POINTS_TO_ADVANCE, requiredSkillPoints - character.uSkillPoints);
    return localization->format(LSTR_CLICKING_HERE_WILL_SPEND_D_SKILL_POINTS, requiredSkillPoints);
}

void GUIWindow_CharacterRecord::createSkillRows() {
    releaseSkillRows();
    _skillsCharacterId = pParty->activeCharacterIndex();
    const Character &character = pParty->activeCharacter();

    GUIFont *font = assets->pFontLucida.get();
    int pitch = font->GetHeight() - 3;

    // A group's header, then a row for each skill the character has, or "None", on vanilla's rows. The second group
    // of a column starts where vanilla's does under the first one's last row.
    auto placeGroup = [&](int group, const Recti &box, int top, std::initializer_list<Skill> skills) {
        Pointi header(box.x + TEXT_INSET, top);
        _skillsPage.moveChild(&_skillGroupNames[group], header);
        _skillsPage.moveChild(&_skillGroupLevels[group], header);

        int y = top;
        int rows = 0;
        for (Skill skill : skills) {
            if (!character.getSkillValue(skill).level())
                continue;

            y += pitch;
            SkillRow &row = _skillRows.emplace_back();
            row.skill = skill;
            row.button = std::make_unique<Button>();
            row.name = std::make_unique<Label>();
            row.level = std::make_unique<Label>();
            Sizei size(box.w - 2 * TEXT_INSET, pitch - 1); // The hit area, a unit taller, ends at the next row.
            row.button->setId(fmt::format("CharacterScreen_Skill{}", std::to_underlying(skill)));
            row.button->setMessage(UIMSG_SkillUp, std::to_underlying(skill));
            row.button->setHintFunction([skill] { return skillUpHint(skill); });
            row.button->setSize(size);
            setUpLabel(*row.name, font, LABEL_ALIGN_LEFT, {size.w, font->GetHeight()});
            setUpLabel(*row.level, font, LABEL_ALIGN_RIGHT, {size.w, font->GetHeight()});
            Pointi position(box.x + TEXT_INSET, y);
            _skillsPage.addChild(row.button.get(), position);
            _skillsPage.addChild(row.name.get(), position);
            _skillsPage.addChild(row.level.get(), position);
            addWidgetButton(row.button.get());
            rows++;
        }

        _noSkills[group].setVisible(rows == 0);
        if (rows == 0) {
            y += pitch;
            _skillsPage.moveChild(&_noSkills[group], {box.x + TEXT_INSET, y});
        }
        return y;
    };

    int top = 2 * font->GetHeight() + 5;
    int y = placeGroup(0, SKILLS_LEFT_BOX, top, allWeaponSkills());
    placeGroup(1, SKILLS_LEFT_BOX, y + 2 * font->GetHeight() - 10, allMagicSkills());
    y = placeGroup(2, SKILLS_RIGHT_BOX, top, allArmorSkills());
    placeGroup(3, SKILLS_RIGHT_BOX, y + 2 * font->GetHeight() - 10, allMiscSkills());
}

void GUIWindow_CharacterRecord::releaseSkillRows() {
    if (_skillsCharacterId == -1)
        return;
    _skillsCharacterId = -1;

    std::vector<Button *> keep;
    for (Button *button : widgetButtons())
        if (button->message() != UIMSG_SkillUp)
            keep.push_back(button);
    removeWidgetButtons();
    for (Button *button : keep)
        addWidgetButton(button);
    for (SkillRow &row : _skillRows)
        for (Widget *widget : std::initializer_list<Widget *>{row.button.get(), row.name.get(), row.level.get()})
            _skillsPage.removeChild(widget);
    _skillRows.clear();
}

void GUIWindow_CharacterRecord::updateSkillsPage(const Character &character) {
    if (_skillsCharacterId != pParty->activeCharacterIndex())
        createSkillRows();

    _skillsTitle.setText(fmt::format("{} {::}{}", localization->str(LSTR_SKILLS_FOR), ui_character_header_text_color.tag(), character.name));
    _skillsSkillPoints.setText(fmt::format("{}: {::}{}", localization->str(LSTR_SKILL_POINTS),
                                           (character.uSkillPoints ? ui_character_bonus_text_color : ui_character_default_text_color).tag(),
                                           character.uSkillPoints));

    for (SkillRow &row : _skillRows) {
        Skill skill = row.skill;
        int level = character.getSkillValue(skill).level();
        Mastery mastery = character.getSkillValue(skill).mastery();
        bool investable = skills_max_level[skill] != 1;

        Color color = colorTable.White;
        Color masteryColor = ui_character_header_text_color;
        if (character.uSkillPoints > level && investable)
            color = ui_character_skill_upgradeable_color;
        if (row.button->isHovered()) {
            if (character.uSkillPoints > level && skills_max_level[skill] > level && investable) {
                color = ui_character_bonus_text_color;
            } else {
                color = ui_character_skill_default_color;
            }
            masteryColor = color;
        }

        std::string name(localization->skillName(skill));
        if (mastery != MASTERY_NOVICE)
            name = fmt::format("{} {::}{}", name, masteryColor.tag(), localization->masteryName(mastery));
        row.name->setColor(color);
        row.name->setText(std::move(name));
        row.level->setColor(color);
        row.level->setText(investable || mastery != MASTERY_NOVICE ? std::to_string(level) : "-");
    }
}

int GUIWindow_CharacterRecord::statAt(Pointi point) const {
    auto rowContains = [&](const GridPanel &grid, const Label &name) {
        return Recti(grid.rect().x, name.rect().y, grid.rect().w, name.rect().h).contains(point);
    };

    int index = 0;
    auto find = [&](const GridPanel &grid, std::span<const StatRow> rows) {
        for (const StatRow &row : rows) {
            if (rowContains(grid, row.name))
                return true;
            index++;
        }
        return false;
    };
    if (find(_attributesGrid, _attributes) || find(_vitalsGrid, _vitals))
        return index;
    for (const Label *label : {&_condition, &_quickSpell}) {
        if (rowContains(_conditionGrid, *label))
            return index;
        index++;
    }
    if (find(_levelGrid, _level) || find(_combatGrid, _combat) || find(_resistancesGrid, _resistances))
        return index;
    Recti skillPoints = _statsSkillPoints.rect(); // The label spans the header, its text is right-aligned in it.
    int textWidth = assets->pFontArrus->GetLineWidth(_statsSkillPoints.text());
    if (Recti(skillPoints.x + skillPoints.w - textWidth, skillPoints.y, textWidth, skillPoints.h).contains(point))
        return index;
    return -1;
}

void GUIWindow_CharacterRecord::updateStatsPage(Character &character) {
    _statsTitle.setColor(ui_character_header_text_color);
    _statsTitle.setText(NameAndTitle(character.name, character.classType));
    _statsSkillPoints.setText(fmt::format("{}: {::}{}", localization->str(LSTR_SKILL_POINTS),
                                          (character.uSkillPoints ? ui_character_bonus_text_color : ui_character_default_text_color).tag(),
                                          character.uSkillPoints));

    auto setPair = [](StatRow &row, LstrId name, int current, int maximum) {
        row.name.setText(std::string(localization->str(name)));
        row.value.setColor(UI_GetHealthManaAndOtherQualitiesStringColor(current, maximum));
        row.value.setText(std::to_string(current));
        row.slash.setText(" / ");
        row.maximum.setText(std::to_string(maximum));
        row.wide.setText("");
    };
    auto setWide = [](StatRow &row, LstrId name, Color color, std::string text) {
        row.name.setText(std::string(localization->str(name)));
        row.value.setText("");
        row.slash.setText("");
        row.maximum.setText("");
        row.wide.setColor(color);
        row.wide.setText(std::move(text));
    };

    setPair(_attributes[0], LSTR_MIGHT, character.GetActualMight(), character.GetBaseMight());
    setPair(_attributes[1], LSTR_INTELLECT, character.GetActualIntelligence(), character.GetBaseIntelligence());
    setPair(_attributes[2], LSTR_PERSONALITY, character.GetActualPersonality(), character.GetBasePersonality());
    setPair(_attributes[3], LSTR_ENDURANCE, character.GetActualEndurance(), character.GetBaseEndurance());
    setPair(_attributes[4], LSTR_ACCURACY, character.GetActualAccuracy(), character.GetBaseAccuracy());
    setPair(_attributes[5], LSTR_SPEED, character.GetActualSpeed(), character.GetBaseSpeed());
    setPair(_attributes[6], LSTR_LUCK, character.GetActualLuck(), character.GetBaseLuck());
    setPair(_vitals[0], LSTR_HIT_POINTS, character.health, character.GetMaxHealth());
    setPair(_vitals[1], LSTR_SPELL_POINTS, character.mana, character.GetMaxMana());
    setPair(_vitals[2], LSTR_ARMOR_CLASS, character.GetActualAC(), character.GetBaseAC());

    Condition condition = character.GetMajorConditionIdx();
    _condition.setText(fmt::format("{}: {::}{}", localization->str(LSTR_CONDITION), GetConditionDrawColor(condition).tag(),
                                   localization->characterConditionName(condition)));
    std::string spellName(localization->str(LSTR_NONE));
    if (character.uQuickSpell != SPELL_NONE)
        spellName = pSpellStats->pInfos[character.uQuickSpell].pShortName;
    _quickSpell.setText(fmt::format("{}: {}", localization->str(LSTR_QUICK_SPELL), spellName));

    setPair(_level[0], LSTR_AGE, character.GetActualAge(), character.GetBaseAge());
    setPair(_level[1], LSTR_LEVEL, character.GetActualLevel(), character.GetBaseLevel());
    setWide(_level[2], character.experience <= 9999999 ? LSTR_EXPERIENCE : LSTR_EXP, character.GetExperienceDisplayColor(),
            std::to_string(character.experience));

    std::array<std::pair<LstrId, std::string>, 4> combat = {{
        {LSTR_ATTACK, fmt::format("{:+}", character.GetActualAttack(false))},
        {LSTR_DAMAGE, character.GetMeleeDamageString()},
        {LSTR_SHOOT, fmt::format("{:+}", character.GetRangedAttack())},
        {LSTR_DAMAGE, character.GetRangedDamageString()},
    }};
    for (int i = 0; i < combat.size(); i++) {
        _combat[i].name.setText(std::string(localization->str(combat[i].first)));
        _combat[i].value.setText(combat[i].second);
    }

    std::array<std::pair<LstrId, DamageType>, 6> resistances = {{
        {LSTR_FIRE, DAMAGE_FIRE}, {LSTR_AIR, DAMAGE_AIR}, {LSTR_WATER, DAMAGE_WATER},
        {LSTR_EARTH, DAMAGE_EARTH}, {LSTR_MIND, DAMAGE_MIND}, {LSTR_BODY, DAMAGE_BODY},
    }};
    for (int i = 0; i < resistances.size(); i++) {
        auto [name, damageType] = resistances[i];
        Attribute resistance = *resistanceForDamageType(damageType);
        int current = character.GetActualResistance(resistance);
        int maximum = character.GetBaseResistance(resistance);
        if (character.isImmuneTo(damageType)) {
            setWide(_resistances[i], name, UI_GetHealthManaAndOtherQualitiesStringColor(current, maximum),
                    std::string(localization->str(LSTR_IMMUNE)));
        } else {
            setPair(_resistances[i], name, current, maximum);
        }
    }
}

void GUIWindow_CharacterRecord::updateAwardsPage() {
    if (_awardsCharacterId != pParty->activeCharacterIndex())
        fillAwardsData();
    const Character &character = pParty->activeCharacter();
    _awardsTitle.setText(fmt::format("{} {::}{}", localization->str(LSTR_AWARDS_FOR), ui_character_header_text_color.tag(),
                                     NameAndTitle(character.name, character.classType)));
    _awardsScroll.setPosition(_startAwardElem);

    if (_shownAwardsStart == _startAwardElem)
        return;
    _shownAwardsStart = _startAwardElem;

    for (std::unique_ptr<Label> &label : _awardLabels)
        _awardsPage.removeChild(label.get());
    _awardLabels.clear();

    GUIFont *font = assets->pFontArrus.get();
    int width = AWARDS_BOX.w - 2 * TEXT_INSET;
    int y = AWARDS_BOX.y + TEXT_INSET;
    for (int i = _startAwardElem; i < _achievedAwardsList.size(); i++) {
        std::string text = getAchievedAwardsString(i);
        std::unique_ptr<Label> label = std::make_unique<Label>();
        label->setFont(font);
        label->setWordWrap(true);
        label->setFixedWidth(width);
        label->setColor(ui_character_award_color[pAwards[_achievedAwardsList[i]].uPriority % 6]);
        int height = font->CalcTextHeight(text, width, 0); // What vanilla spaces the awards by, and fillAwardsData() too.
        label->setText(std::move(text));
        if (y + height > AWARDS_BOX.y + AWARDS_BOX.h - TEXT_INSET && !_awardLabels.empty())
            break; // Shown when the list is scrolled down.
        _awardsPage.addChild(label.get(), {AWARDS_BOX.x + TEXT_INSET, y});
        _awardLabels.push_back(std::move(label));
        y += height + AWARD_SPACING;
    }
}

void GUIWindow_CharacterRecord::fillAwardsData() {
    const Character &character = pParty->activeCharacter();

    _awardsCharacterId = pParty->activeCharacterIndex();
    _startAwardElem = 0;
    _shownAwardsStart = -1;

    _achievedAwardsList.clear();
    for (AwardId awardId : allAwards())
        if (character._achievedAwardsBits[awardId] && !pAwards[awardId].pText.empty())
            _achievedAwardsList.push_back(awardId);

    std::ranges::stable_sort(_achievedAwardsList, std::less{}, [](AwardId award) { return pAwards[award].uPriority; });

    // The last position shows the last awards that fit.
    GUIFont *font = assets->pFontArrus.get();
    int width = AWARDS_BOX.w - 2 * TEXT_INSET;
    int space = AWARDS_BOX.h - 2 * TEXT_INSET;
    int maximum = _achievedAwardsList.size();
    int height = 0;
    while (maximum > 0) {
        height += font->CalcTextHeight(getAchievedAwardsString(maximum - 1), width, 0) + (height ? AWARD_SPACING : 0);
        if (height > space && maximum < _achievedAwardsList.size())
            break;
        maximum--;
    }
    _awardsScroll.setMaximum(maximum);
}

void WetsuitOn(int characterIndex) {
    Character *player = &pParty->pCharacters[characterIndex];
    int texture_num = std::to_underlying(player->bodyType());
    paperdoll_dbods[characterIndex] = assets->getIcon(fmt::format("pc23v{}Bod", texture_num));  // Body texture
    paperdoll_dlads[characterIndex] = assets->getIcon(fmt::format("pc23v{}lad", texture_num));  // Left Hand
    paperdoll_dlaus[characterIndex] = assets->getIcon(fmt::format("pc23v{}lau", texture_num));  // Left Hand2
    paperdoll_drhs[characterIndex] = assets->getIcon(fmt::format("pc23v{}rh", texture_num));  // Right Hand
    paperdoll_dlhs[characterIndex] = assets->getIcon(fmt::format("pc23v{}lh", texture_num));  // Left Palm
    paperdoll_dlhus[characterIndex] = assets->getIcon(fmt::format("pc23v{}lhu", texture_num));  // Left Fist

    if (player->uCurrentFace == 12 || player->uCurrentFace == 13)
        paperdoll_dbrds[player->uCurrentFace] = nullptr;
    paperdoll_flying_feet[player->uCurrentFace] = nullptr;
}

void WetsuitOff(int characterIndex) {
    Character *player = &pParty->pCharacters[characterIndex];

    paperdoll_dbods[characterIndex] = assets->getIcon(dbod_texnames_by_face[player->uCurrentFace]);
    paperdoll_dlads[characterIndex] = assets->getIcon(dlad_texnames_by_face[player->uCurrentFace]);
    paperdoll_dlaus[characterIndex] = assets->getIcon(dlau_texnames_by_face[player->uCurrentFace]);
    paperdoll_drhs[characterIndex] = assets->getIcon(drh_texnames_by_face[player->uCurrentFace]);
    paperdoll_dlhs[characterIndex] = assets->getIcon(dlh_texnames_by_face[player->uCurrentFace]);
    paperdoll_dlhus[characterIndex] = assets->getIcon(dlhu_texnames_by_face[player->uCurrentFace]);

    if (player->uCurrentFace == 12 || player->uCurrentFace == 13)
        paperdoll_dbrds[player->uCurrentFace] = assets->getIcon(fmt::format("pc{:02}brd", player->uCurrentFace + 1));

    paperdoll_flying_feet[player->uCurrentFace] = assets->getIcon(fmt::format("item281pc{:02}", player->uCurrentFace + 1));
}

//----- (00468F8A) --------------------------------------------------------
void OnPaperdollLeftClick() {
    Pointi legacyMouse = GameUI_LegacyPoint(mouse->position());
    int mousex = legacyMouse.x;
    int mousey = legacyMouse.y;

    static constexpr int RingsX[6] = {0x1EA, 0x21A, 0x248, 0x1EA, 0x21A, 0x248};
    static constexpr int RingsY[6] = {0x0CA, 0x0CA, 0x0CA, 0x0FA, 0x0FA, 0x0FA};

    static constexpr int glovex = 586;
    static constexpr int glovey = 88;

    static constexpr int amuletx = 493;
    static constexpr int amulety = 91;

    int cellSize = 32;
    ItemSlot pos = ITEM_SLOT_INVALID;

    // uint16_t v5; // ax@7
    // int equippos; // esi@27
    // int v8; // eax@29
    Skill pSkillType = SKILL_INVALID;

    ItemType pEquipType = ITEM_TYPE_INVALID;
    CastSpellInfo *pSpellInfo;

    InventoryEntry twohandedequip;
    Item _this;  // [sp+Ch] [bp-40h]@1
    _this.Reset();
    InventoryEntry mainhandequip = pParty->activeCharacter().inventory.entry(ITEM_SLOT_MAIN_HAND);
    InventoryEntry shieldequip = pParty->activeCharacter().inventory.entry(ITEM_SLOT_OFF_HAND);

    if (mainhandequip && mainhandequip->type() == ITEM_TYPE_TWO_HANDED)
        twohandedequip = mainhandequip;

    ItemId pickeditem = pParty->pPickedItem.itemId;

    if (pParty->pPickedItem.itemId != ITEM_NULL) {  // hold item
        pEquipType = pParty->pPickedItem.type();
        pSkillType = pParty->pPickedItem.skill();

        if (pSkillType == SKILL_SPEAR) {
            if (shieldequip) {
                // cant use spear in one hand till master
                if (pParty->activeCharacter().getActualSkillValue(SKILL_SPEAR).mastery() < MASTERY_MASTER) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);

                    return;
                }

                pickeditem = pParty->pPickedItem.itemId;
            }
        } else {
            if ((pSkillType == SKILL_SHIELD || pSkillType == SKILL_SWORD || pSkillType == SKILL_DAGGER) && mainhandequip &&
                mainhandequip->skill() == SKILL_SPEAR) {
                // cant use spear in one hand till master
                if (pParty->activeCharacter().getActualSkillValue(SKILL_SPEAR).mastery() < MASTERY_MASTER) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }
            }
        }

        if (!pParty->activeCharacter().CanEquip_RaceAndAlignmentCheck(pickeditem)) {  // special item checks
            pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
            return;
        }

        switch (pEquipType) {
            case ITEM_TYPE_BOW:
            case ITEM_TYPE_ARMOUR:
            case ITEM_TYPE_HELMET:
            case ITEM_TYPE_BELT:
            case ITEM_TYPE_CLOAK:
            case ITEM_TYPE_GAUNTLETS:
            case ITEM_TYPE_BOOTS:
            case ITEM_TYPE_AMULET: {
                if (!pParty->activeCharacter().HasSkill(pSkillType)) {  // hasnt got the skill to use that
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }

                if (pParty->activeCharacter().hasUnderwaterSuitEquipped() && (pEquipType != ITEM_TYPE_ARMOUR || engine->IsUnderwater())) {  // cant put anything on wearing wetsuit
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }

                bool puttingWetsuitsOn = pParty->pPickedItem.itemId == ITEM_QUEST_WETSUIT;
                bool takingWetsuitsOff = false;

                assert(itemSlotsForItemType(pEquipType).size() == 1);
                ItemSlot slot = itemSlotsForItemType(pEquipType)[0];
                if (InventoryEntry entry = pParty->activeCharacter().inventory.entry(slot)) {
                    Item tmpItem = pParty->activeCharacter().inventory.take(entry);
                    takingWetsuitsOff = tmpItem.itemId == ITEM_QUEST_WETSUIT;
                    pParty->activeCharacter().inventory.equip(slot, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmpItem);
                } else {
                    // Need to check canEquip here b/c we can run out of inventory space. The branch above doesn't need
                    // this check b/c we're freeing space first.
                    if (pParty->activeCharacter().inventory.canEquip(slot)) {
                        pParty->activeCharacter().inventory.equip(slot, pParty->takeHoldingItem());
                    } else {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }
                }

                if (puttingWetsuitsOn)
                    WetsuitOn(pParty->activeCharacterIndex());
                if (takingWetsuitsOff)
                    WetsuitOff(pParty->activeCharacterIndex());

                return;
            }

            case ITEM_TYPE_RING:
                if (pParty->activeCharacter().hasUnderwaterSuitEquipped()) {  // cant put anything
                                                                                        // on wearing wetsuit
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }

                if (!bRingsShownInCharScreen) {  // rings not displayd
                    for (ItemSlot equippos : allRingSlots()) {
                        if (pParty->activeCharacter().inventory.canEquip(equippos)) {
                            pParty->activeCharacter().inventory.equip(equippos, pParty->takeHoldingItem());
                            return;
                        }
                    }

                    // cant fit rings so swap out
                    InventoryEntry freeslot = pParty->activeCharacter().inventory.entry(ITEM_SLOT_RING6);  // slot of last ring
                    if (!freeslot) {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }

                    Item tmp = pParty->activeCharacter().inventory.take(freeslot);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_RING6, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                    return;

                } else {  // rings displayed if in ring area
                    for (int i = 0; i < 6; ++i) {
                        if (mousex >= RingsX[i] &&
                            mousex <= (RingsX[i] + cellSize) &&
                            mousey >= RingsY[i] &&
                            mousey <= (RingsY[i] + cellSize)) {  // check against ring slots
                            pos = ringSlot(i);
                        }
                    }

                    if (pos != ITEM_SLOT_INVALID) {  // we have a position to aim for
                        InventoryEntry entry = pParty->activeCharacter().inventory.entry(pos);
                        if (!entry) {  // no item in slot so just drop
                            if (pParty->activeCharacter().inventory.canEquip(pos)) {  // drop ring into free space
                                pParty->activeCharacter().inventory.equip(pos, pParty->takeHoldingItem());
                                return;
                            }
                        } else {  // item so swap out
                            Item tmp = pParty->activeCharacter().inventory.take(entry);
                            pParty->activeCharacter().inventory.equip(pos, pParty->takeHoldingItem());
                            pParty->setHoldingItem(tmp);
                            return;
                        }
                    } else {  // not click on right area so exit
                        return;
                    }

                    return;  // shouldnt get here but in case??
                }

            case ITEM_TYPE_SHIELD:
                if (pParty->activeCharacter().hasUnderwaterSuitEquipped()) {
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }
                if (!pParty->activeCharacter().HasSkill(pSkillType)) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }
                if (shieldequip) {
                    Item tmp = pParty->activeCharacter().inventory.take(shieldequip);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                    if (!twohandedequip)
                        return;
                } else {
                    if (!pParty->activeCharacter().inventory.canEquip(ITEM_SLOT_OFF_HAND)) {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }
                    if (!twohandedequip) {
                        pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                        return;
                    }
                    Item tmp = pParty->activeCharacter().inventory.take(twohandedequip);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                }
                return;
            case ITEM_TYPE_SINGLE_HANDED:
            case ITEM_TYPE_WAND:
                if (pParty->activeCharacter().hasUnderwaterSuitEquipped() && !isAncientWeapon(pParty->pPickedItem.itemId)) {
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }
                if (!pParty->activeCharacter().HasSkill(pSkillType)) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }
                // dagger at expert or sword at master in left hand
                if (pSkillType == SKILL_DAGGER && (pParty->activeCharacter().getActualSkillValue(SKILL_DAGGER).mastery() >= MASTERY_EXPERT)
                    || pSkillType == SKILL_SWORD && (pParty->activeCharacter().getActualSkillValue(SKILL_SWORD).mastery() >= MASTERY_MASTER)) {
                    if (mousex >= 560) {
                        if (!twohandedequip) {
                            if (shieldequip) {
                                Item tmp = pParty->activeCharacter().inventory.take(shieldequip);
                                pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                                pParty->setHoldingItem(tmp);
                                if (pEquipType != ITEM_TYPE_WAND)
                                    return;
                                break;
                            }
                            if (!pParty->activeCharacter().inventory.canEquip(ITEM_SLOT_OFF_HAND)) {
                                pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                                return;
                            }
                            pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                            if (pEquipType != ITEM_TYPE_WAND) return;
                            break;
                        }
                    }
                }
                if (!mainhandequip) {
                    if (!pParty->activeCharacter().inventory.canEquip(ITEM_SLOT_MAIN_HAND)) {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                    if (pEquipType != ITEM_TYPE_WAND) return;
                    break;
                }

                {
                    Item tmp = pParty->activeCharacter().inventory.take(mainhandequip);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                    break;
                }
            case ITEM_TYPE_TWO_HANDED:
                if (pParty->activeCharacter().hasUnderwaterSuitEquipped()) {
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }
                if (!pParty->activeCharacter().HasSkill(pSkillType)) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }
                if (mainhandequip) {
                    if (shieldequip) {
                        pAudioPlayer->playUISound(SOUND_error);
                        return;
                    }
                    Item tmp = pParty->activeCharacter().inventory.take(mainhandequip);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                } else {
                    if (shieldequip) {
                        Item tmp = pParty->activeCharacter().inventory.take(shieldequip);
                        pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                        pParty->setHoldingItem(tmp);
                    } else if (pParty->activeCharacter().inventory.canEquip(ITEM_SLOT_MAIN_HAND)) {
                        pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                    } else {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }
                }
                return;
                //-------------------------------------------------------------------------------
            default:
                pParty->activeCharacter().useItem(pParty->activeCharacterIndex(), false);
                return;
        }
        return;
    }

    // no hold item

    // check if on rings screen - it doesnt use zbuffer
    if (bRingsShownInCharScreen) {
        // assume slot width 32 as per inventory
        if (mousex < 490 || mousex > 618) return;

        if (mousey < 88 || mousey > 282) return;

        if (mousex >= amuletx && mousex <= (amuletx + cellSize) &&
            mousey >= amulety && mousey <= (amulety + 2 * cellSize)) {
            pos = ITEM_SLOT_AMULET;
        }

        if (mousex >= glovex && mousex <= (glovex + cellSize) &&
            mousey >= glovey && mousey <= (glovey + 2 * cellSize)) {
            pos = ITEM_SLOT_GAUNTLETS;
        }

        for (int i = 0; i < 6; ++i) {
            if (mousex >= RingsX[i] && mousex <= (RingsX[i] + cellSize) &&
                mousey >= RingsY[i] && mousey <= (RingsY[i] + cellSize)) {
                pos = ringSlot(i);
            }
        }

        InventoryEntry entry;
        if (pos != ITEM_SLOT_INVALID)
            entry = pParty->activeCharacter().inventory.entry(pos);

        if (!entry) return;
        // pParty->activeCharacter().get

        // enchant / recharge item
        if (IsEnchantingInProgress) {
            pSpellInfo = pGUIWindow_CastTargetedSpell->spellInfo();
            pSpellInfo->flags &= ~ON_CAST_TargetedEnchantment;
            pSpellInfo->targetCharacterIndex = pParty->activeCharacterIndex();
            pSpellInfo->targetInventoryIndex = entry.index();

            ptr_50C9A4_ItemToEnchant = entry.get();
            IsEnchantingInProgress = false;
            engine->_messageQueue->clear();
            mouse->SetCursorImage("MICON1");
            AfterEnchClickEventId = UIMSG_Escape;
            AfterEnchClickEventSecondParam = 0;
            AfterEnchClickEventTimeout = Duration::fromRealtimeSeconds(2);
        } else if (!ptr_50C9A4_ItemToEnchant) {
            pParty->setHoldingItem(pParty->activeCharacter().inventory.take(entry));
        }

        // for (unsigned i = 0; i < 6; ++i)
        //{
        // if (!player->pEquipment.uRings[i])
        //  continue;

        // CharacterUI_DrawItem(pPaperdollRingsX[i], pPaperdollRingsY[i],
        // &player->pInventoryItemList[player->pEquipment.uRings[i] - 1],
        //  player->pEquipment.uRings[i]);
        //}
        // if (player->pEquipment.uAmulet)
        // CharacterUI_DrawItem(493, 91, player->GetAmuletItem(),
        // player->pEquipment.uAmulet);
        // if (player->pEquipment.uGlove)
        // CharacterUI_DrawItem(586, 88, player->GetGloveItem(),
        // player->pEquipment.uGlove);

    } else {  // z picking as before
        int v34 = equipmentHitMap.query(GameUI_LegacyPoint(mouse->position()), -1);
        InventoryEntry entry = pParty->activeCharacter().inventory.entry(v34);

        if (entry) {
            pEquipType = entry->type();
            if (entry->itemId == ITEM_QUEST_WETSUIT) {
                if (engine->IsUnderwater()) {
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }
                WetsuitOff(pParty->activeCharacterIndex());
            }

            if (IsEnchantingInProgress) {
                pSpellInfo = pGUIWindow_CastTargetedSpell->spellInfo();
                pSpellInfo->flags &= ~ON_CAST_TargetedEnchantment;
                pSpellInfo->targetCharacterIndex = pParty->activeCharacterIndex();
                pSpellInfo->targetInventoryIndex = entry.index();

                ptr_50C9A4_ItemToEnchant = entry.get();
                IsEnchantingInProgress = false;
                engine->_messageQueue->clear();
                mouse->SetCursorImage("MICON1");
                AfterEnchClickEventId = UIMSG_Escape;
                AfterEnchClickEventSecondParam = 0;
                AfterEnchClickEventTimeout = Duration::fromRealtimeSeconds(2);
            } else if (!ptr_50C9A4_ItemToEnchant) {
                pParty->setHoldingItem(pParty->activeCharacter().inventory.take(entry));
            }
        } else {
            if (InventoryEntry entry = pParty->activeCharacter().inventory.entry(ITEM_SLOT_BOW))
                pParty->setHoldingItem(pParty->activeCharacter().inventory.take(entry));
        }
    }
}

bool ringscreenactive() { return bRingsShownInCharScreen; }
