#include "UICharacter.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/ItemEnumFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Data/AwardEnumFunctions.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Timer.h"
#include "Engine/Tables/AwardTable.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Data/AwardEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/GUIButton.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/ItemGrid.h"
#include "GUI/UI/UIInventory.h"
#include "GUI/Widgets/PaperdollWidget.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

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

std::shared_ptr<GraphicsImage> ui_character_skills_background;
std::shared_ptr<GraphicsImage> ui_character_awards_background;
std::shared_ptr<GraphicsImage> ui_character_stats_background;
std::shared_ptr<GraphicsImage> ui_character_inventory_background;
std::shared_ptr<GraphicsImage> ui_character_inventory_background_strip;
static std::shared_ptr<GraphicsImage> scrollstop;

Recti savedInventoryLeftClickButtonRect;

GUIWindow_CharacterRecord::GUIWindow_CharacterRecord(ScreenType screen)
    : GUIWindow(WINDOW_CHARACTER_RECORD, {0, 0}, render->GetRenderDimensions()) {
    gameTimer->setPaused(true);
    bRingsShownInCharScreen = false;
    CharacterUI_LoadPaperdollTextures();
    current_screen_type = screen;

    pCharacterScreen_StatsBtn = CreateButton(pViewport.topLeft() + Pointi(12, 308),
                                             paperdoll_dbrds[9]->size(), BUTTON_TYPE_NORMAL, 0,
                                             UIMSG_ClickStatsBtn, 0, INPUT_ACTION_OPEN_STATS, localization->str(LSTR_STATS),
                                             {{paperdoll_dbrds[10], paperdoll_dbrds[9]}});
    pCharacterScreen_SkillsBtn = CreateButton(pViewport.topLeft() + Pointi(102, 308),
                                              paperdoll_dbrds[7]->size(), BUTTON_TYPE_NORMAL, 0,
                                              UIMSG_ClickSkillsBtn, 0, INPUT_ACTION_OPEN_SKILLS, localization->str(LSTR_SKILLS),
                                              {{paperdoll_dbrds[8], paperdoll_dbrds[7]}});
    pCharacterScreen_InventoryBtn = CreateButton(pViewport.topLeft() + Pointi(192, 308),
                                                 paperdoll_dbrds[5]->size(), BUTTON_TYPE_NORMAL, 0,
                                                 UIMSG_ClickInventoryBtn, 0, INPUT_ACTION_OPEN_INVENTORY,
                                                 localization->str(LSTR_INVENTORY),
                                                 {{paperdoll_dbrds[6], paperdoll_dbrds[5]}});
    pCharacterScreen_AwardsBtn = CreateButton(pViewport.topLeft() + Pointi(282, 308),
                                              paperdoll_dbrds[3]->size(), BUTTON_TYPE_NORMAL, 0,
                                              UIMSG_ClickAwardsBtn, 0, INPUT_ACTION_OPEN_AWARDS, localization->str(LSTR_AWARDS),
                                              {{paperdoll_dbrds[4], paperdoll_dbrds[3]}});
    pCharacterScreen_ExitBtn = CreateButton("CharacterScreen_Exit", pViewport.topLeft() + Pointi(371, 308),
                                            paperdoll_dbrds[1]->size(), BUTTON_TYPE_NORMAL, 0,
                                            UIMSG_ClickExitCharacterWindowBtn, 0, INPUT_ACTION_INVALID,
                                            localization->str(LSTR_EXIT_DIALOGUE),
                                            {{paperdoll_dbrds[2], paperdoll_dbrds[1]}});
    CreateButton({0, 0}, {476, 345}, BUTTON_TYPE_NORMAL, 0, UIMSG_InventoryLeftClick, 0);
    pCharacterScreen_DetalizBtn = CreateButton({600, 300}, {30, 30}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ChangeDetaliz, 0, INPUT_ACTION_INVALID, localization->str(LSTR_DETAIL_TOGGLE));
    pCharacterScreen_DollBtn = CreateButton("CharacterScreen_Doll", {476, 0}, {164, 345}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickPaperdoll, 0);

    CreateCharacterButtons();

    fillAwardsData();

    ui_character_skills_background = assets->getIcon("fr_skill");
    ui_character_awards_background = assets->getIcon("fr_award");
    ui_character_stats_background = assets->getIcon("fr_stats");
    ui_character_inventory_background_strip = assets->getIcon("fr_strip");

    scrollstop = assets->getIcon("con_x");
}

void GUIWindow_CharacterRecord::releaseAwardsScrollBar() {
    if (_awardsScrollBarCreated) {
        _awardsScrollBarCreated = false;
        pBtn_Scroll->Release();
        pBtn_Up->Release();
        pBtn_Down->Release();
        pBtn_Down = 0;
        pBtn_Up = 0;
        for (GUIButton *pButton : pGUIWindow_CurrentMenu->vButtons)
            if (pButton->msg == UIMSG_InventoryLeftClick)
                pButton->rect = savedInventoryLeftClickButtonRect;
    }
}

void GUIWindow_CharacterRecord::createAwardsScrollBar() {
    if (!_awardsScrollBarCreated) {
        _awardsScrollBarCreated = true;
        for (GUIButton *pButton : pGUIWindow_CurrentMenu->vButtons) {
            if (pButton->msg == UIMSG_InventoryLeftClick) {
                savedInventoryLeftClickButtonRect = pButton->rect;
                pButton->rect = {};
            }
        }
        pBtn_Up = pGUIWindow_CurrentMenu->CreateButton({438, 46}, ui_ar_up_up->size(), BUTTON_TYPE_NORMAL, 0,
                                                       UIMSG_ClickAwardsUpBtn, 0, INPUT_ACTION_INVALID, "", {{ui_ar_up_up, ui_ar_up_dn}});
        pBtn_Down = pGUIWindow_CurrentMenu->CreateButton({438, 292}, ui_ar_dn_up->size(), BUTTON_TYPE_NORMAL, 0,
                                                         UIMSG_ClickAwardsDownBtn, 0, INPUT_ACTION_INVALID, "", {{ui_ar_dn_up, ui_ar_dn_dn}});
        pBtn_Scroll = pGUIWindow_CurrentMenu->CreateButton({440, 62}, {16, 232}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickAwardScrollBar, 0, INPUT_ACTION_INVALID, "");
    }
}

void GUIWindow_CharacterRecord::Update() {
    if (!pParty->hasActiveCharacter())
        return;
    auto player = &pParty->activeCharacter();

    switch (current_character_screen_window) {
        case WINDOW_CHARACTER_STATS: {
            CharacterUI_ReleaseButtons();
            releaseAwardsScrollBar();
            CharacterUI_StatsTab_Draw(player);
            render->DrawQuad2D(assets->getIcon("ib-cd1-d"), pCharacterScreen_StatsBtn->rect.topLeft());
            break;
        }
        case WINDOW_CHARACTER_SKILLS: {
            if (_skillButtonsCharacterId != pParty->activeCharacterIndex()) {
                CharacterUI_ReleaseButtons();
                CharacterUI_SkillsTab_CreateButtons();
            }
            releaseAwardsScrollBar();
            CharacterUI_SkillsTab_Draw(player);
            render->DrawQuad2D(assets->getIcon("ib-cd2-d"), pCharacterScreen_SkillsBtn->rect.topLeft());
            break;
        }
        case WINDOW_CHARACTER_AWARDS: {
            CharacterUI_ReleaseButtons();
            createAwardsScrollBar();
            CharacterUI_AwardsTab_Draw(player);
            render->DrawQuad2D(assets->getIcon("ib-cd4-d"), pCharacterScreen_AwardsBtn->rect.topLeft());
            break;
        }
        case WINDOW_CHARACTER_INVENTORY: {
            CharacterUI_ReleaseButtons();
            releaseAwardsScrollBar();
            CharacterUI_InventoryTab_Draw(player, false);
            render->DrawQuad2D(assets->getIcon("ib-cd3-d"), pCharacterScreen_InventoryBtn->rect.topLeft());
            break;
        }
        default:
            assert(false);
            break;
    }

    if (bRingsShownInCharScreen) {
        CharacterUI_DrawPaperdollWithRingOverlay(player);
    } else {
        CharacterUI_DrawPaperdoll(player);
    }
}

void GUIWindow_CharacterRecord::ShowStatsTab() {
    current_character_screen_window = WINDOW_CHARACTER_STATS;
    CharacterUI_ReleaseButtons();
    releaseAwardsScrollBar();
    new OnButtonClick3(WINDOW_CHARACTER_STATS,
        pCharacterScreen_StatsBtn->rect.topLeft(), {0, 0}, pCharacterScreen_StatsBtn);
}

void GUIWindow_CharacterRecord::ShowSkillsTab() {
    current_character_screen_window = WINDOW_CHARACTER_SKILLS;
    CharacterUI_ReleaseButtons();
    releaseAwardsScrollBar();
    CharacterUI_SkillsTab_CreateButtons();
    new OnButtonClick3(WINDOW_CHARACTER_SKILLS,
        pCharacterScreen_SkillsBtn->rect.topLeft(), {0, 0}, pCharacterScreen_SkillsBtn);
}

void GUIWindow_CharacterRecord::ShowInventoryTab() {
    current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
    releaseAwardsScrollBar();
    CharacterUI_ReleaseButtons();
    new OnButtonClick3(WINDOW_CHARACTER_INVENTORY,
        pCharacterScreen_InventoryBtn->rect.topLeft(), {0, 0}, pCharacterScreen_InventoryBtn);
}

void GUIWindow_CharacterRecord::ShowAwardsTab() {
    releaseAwardsScrollBar();
    CharacterUI_ReleaseButtons();
    createAwardsScrollBar();
    current_character_screen_window = WINDOW_CHARACTER_AWARDS;
    new OnButtonClick3(WINDOW_CHARACTER_AWARDS,
        pCharacterScreen_AwardsBtn->rect.topLeft(), {0, 0}, pCharacterScreen_AwardsBtn);
    fillAwardsData();
}

void GUIWindow_CharacterRecord::ToggleRingsOverlay() {
    int x, y, w, h;

    bRingsShownInCharScreen ^= 1;
    pCharacterScreen_DetalizBtn->Release();
    pCharacterScreen_DollBtn->Release();
    if (bRingsShownInCharScreen) {
        h = ui_exit_cancel_button_background->height();
        w = ui_exit_cancel_button_background->width();
        y = 445;
        x = 471;
    } else {
        h = 30;
        w = 30;
        y = 300;
        x = 600;
    }
    pCharacterScreen_DetalizBtn = pGUIWindow_CurrentMenu->CreateButton({x, y}, {w, h}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ChangeDetaliz, 0, INPUT_ACTION_INVALID, localization->str(LSTR_DETAIL_TOGGLE));
    pCharacterScreen_DollBtn = pGUIWindow_CurrentMenu->CreateButton("CharacterScreen_Doll", {476, 0}, {164, 345}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickPaperdoll, 0);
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
    CS_inventory_window->CreateButton({0, 0}, {0x1DCu, 0x159u}, BUTTON_TYPE_NORMAL, 0, UIMSG_InventoryLeftClick, 0);
    pCharacterScreen_DollBtn = CS_inventory_window->CreateButton("CharacterScreen_Doll", {0x1DCu, 0}, {0xA4u, 0x159u}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickPaperdoll, 0);

    CS_inventory_window->CreateCharacterButtons();

    return CS_inventory_window;
}

static int drawSkillTable(Character *player, int x, int y, const std::initializer_list<Skill> skill_list,
                          int right_margin, std::string_view skill_group_name) {
    int y_offset = y;
    Pointi pt = mouse->position();

    auto str = fmt::format("{}\r{:03}{}", skill_group_name, right_margin, localization->str(LSTR_LEVEL));
    GUIWindow::DrawText(assets->pFontArrus.get(), {x, y}, ui_character_header_text_color, str, pGUIWindow_CurrentMenu->frameRect);

    int num_skills_drawn = 0;
    for (Skill skill : skill_list) {
        for (size_t j = 0; j < pGUIWindow_CurrentMenu->vButtons.size(); ++j) {
            GUIButton *button = pGUIWindow_CurrentMenu->GetControl(j);
            if ((short)(button->uData) >= 0)
                continue; // skips an of the stats skills innv awards buttons

            if (static_cast<Skill>(button->uData & 0x7FFF) != skill)
                continue; // skips buttons that dont match skill

            ++num_skills_drawn;
            y_offset = button->rect.y;

            int skill_level = player->getSkillValue(skill).level();

            Color skill_color = colorTable.White;
            Color skill_mastery_color;
            if (player->uSkillPoints > skill_level && skills_max_level[skill] != 1)
                skill_color = ui_character_skill_upgradeable_color;

            if (button->Contains(pt)) {
                if (player->uSkillPoints > skill_level && skills_max_level[skill] > skill_level && skills_max_level[skill] != 1) {
                    skill_mastery_color = ui_character_bonus_text_color;
                } else {
                    skill_mastery_color = ui_character_skill_default_color;
                }
                skill_color = skill_mastery_color;
            }

            Mastery skill_mastery = player->getSkillValue(skill).mastery();
            if (skill_mastery == MASTERY_NOVICE) {
                std::string Strsk;
                if (skills_max_level[skill] == 1) { // Non-investable skill
                    Strsk = fmt::format("{}\r{:03}-", localization->skillName(skill), right_margin);
                } else {
                    Strsk = fmt::format("{}\r{:03}{}", localization->skillName(skill), right_margin, skill_level);
                }
                GUIWindow::DrawText(assets->pFontLucida.get(), {x, button->rect.y}, skill_color, Strsk, pGUIWindow_CurrentMenu->frameRect);
            } else {
                std::string skill_level_str = skill_mastery == MASTERY_NOVICE ? "" : localization->masteryName(skill_mastery);

                if (skill_mastery_color == Color())
                    skill_mastery_color = ui_character_header_text_color;

                auto Strsk = fmt::format("{} {::}{}{::}\r{:03}{}",
                        localization->skillName(skill), skill_mastery_color.tag(), skill_level_str, skill_color.tag(), right_margin, skill_level);
                GUIWindow::DrawText(assets->pFontLucida.get(), {x, button->rect.y}, skill_color, Strsk, pGUIWindow_CurrentMenu->frameRect);
            }
        }
    }

    if (!num_skills_drawn) {
        y_offset += assets->pFontLucida->GetHeight() - 3;
        GUIWindow::DrawText(assets->pFontLucida.get(), {x, y_offset}, colorTable.White, localization->str(LSTR_NONE), pGUIWindow_CurrentMenu->frameRect);
    }

    return y_offset;
}

//----- (00419719) --------------------------------------------------------
void GUIWindow_CharacterRecord::CharacterUI_SkillsTab_Draw(Character *player) {
    render->DrawQuad2D(ui_character_skills_background, {8, 8});

    auto str = fmt::format(
        "{} {::}{}\f00000\r177{}: {::}{}\f00000", // ^Pv[]
                     localization->str(LSTR_SKILLS_FOR),
                     ui_character_header_text_color.tag(), player->name,
                     localization->str(LSTR_SKILL_POINTS),
                     player->uSkillPoints ? ui_character_bonus_text_color.tag()
                                          : ui_character_default_text_color.tag(),
                     player->uSkillPoints);
    GUIWindow::DrawText(assets->pFontArrus.get(), {24, 18}, colorTable.White, str, pGUIWindow_CurrentMenu->frameRect);

    int y = 2 * assets->pFontLucida->GetHeight() + 13;
    y = drawSkillTable(player, 24, y, allWeaponSkills(), 400, localization->str(LSTR_WEAPONS));

    y += 2 * assets->pFontLucida->GetHeight() - 10;
    drawSkillTable(player, 24, y, allMagicSkills(), 400, localization->str(LSTR_MAGIC));

    y = 2 * assets->pFontLucida->GetHeight() + 13;
    y = drawSkillTable(player, 248, y, allArmorSkills(), 177, localization->str(LSTR_ARMOR));

    y += 2 * assets->pFontLucida->GetHeight() - 10;
    y = drawSkillTable(player, 248, y, allMiscSkills(), 177, localization->str(LSTR_MISC));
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
    if (!_awardLimitReached)
        _startAwardElem++;
}

void GUIWindow_CharacterRecord::clickAwardsScroll(int yPos) {
    if (!_scrollableAwardSteps)
        return;

    int segmentHeight = pBtn_Scroll->rect.h / _scrollableAwardSteps;

    _startAwardElem = std::clamp((int)std::round((float)(yPos - pBtn_Scroll->rect.y) / segmentHeight), 0, _scrollableAwardSteps);
}

void GUIWindow_CharacterRecord::CharacterUI_AwardsTab_Draw(Character *player) {
    Recti window(12, 48, 424, 290);
    int stopPos = 0;

    render->DrawQuad2D(ui_character_awards_background, {8, 8});

    std::string str = fmt::format("{} {::}{}\f00000", localization->str(LSTR_AWARDS_FOR),
                                  ui_character_header_text_color.tag(), NameAndTitle(player->name, player->classType));

    GUIWindow::DrawText(assets->pFontArrus.get(), {24, 18}, colorTable.White, str, pGUIWindow_CurrentMenu->frameRect);


    if (_awardsCharacterId != pParty->activeCharacterIndex())
        fillAwardsData();

    int currentlyDisplayedElems = 0;
    for (int i = _startAwardElem; i < _achievedAwardsList.size(); ++i) {
        std::string str = getAchievedAwardsString(i);

        GUIWindow::DrawText(assets->pFontArrus.get(), {0, 0}, ui_character_award_color[pAwards[_achievedAwardsList[i]].uPriority % 6], str, window);
        window.y = assets->pFontArrus->CalcTextHeight(str, window.w, 0) + window.y + 8;
        currentlyDisplayedElems++;
        if (window.y > window.h)
            break;
    }

    _awardLimitReached = (_startAwardElem + currentlyDisplayedElems) == _achievedAwardsList.size();

    if (_startAwardElem) {
        if (!_awardLimitReached) {
            stopPos = (float(_startAwardElem) / _scrollableAwardSteps) * 211.0f;
        } else {
            stopPos = 211;
        }
    }
    render->DrawQuad2D(scrollstop, {439, 65 + stopPos});
}

//----- (0041A2C1) --------------------------------------------------------
int GetSizeInInventorySlots(int uNumPixels) {
    if (uNumPixels < 14)
        uNumPixels = 14;

    return ((uNumPixels - 14) >> 5) + 1;
}

//----- (0041A556) --------------------------------------------------------
void draw_leather() {
    render->DrawQuad2D(ui_leather_mm7, {8, 8});
}

//----- (0041A2D1) --------------------------------------------------------
void CharacterUI_InventoryTab_Draw(Character *player, bool Cover_Strip) {
    render->DrawQuad2D(ui_character_inventory_background, {8, 8});

    if (Cover_Strip) {
        ui_character_inventory_background_strip = assets->getIcon("fr_strip");
        render->DrawQuad2D(ui_character_inventory_background_strip, {8, 305});
    }

    render->SetUIClipRect({ 14, 17, 32 * 14, 32 * 9 });
    CharacterUI_DrawPickedItemUnderlay({ 14, 17 });
    render->ResetUIClipRect();

    // The backpack follows the setting only on the character screen. In shops, at chests and for item spells its
    // unidentified items are always green.
    // TODO(captainurist): vanilla MM7 does that only in shops. Chests and item spells should follow the setting too.
    bool markUnidentified = engine->config->gameplay.ShowUndentifiedItem.value() || Cover_Strip;
    for (InventoryEntry entry : player->inventory.entries()) {
        if (entry.zone() != INVENTORY_ZONE_GRID)
            continue;

        Pointi cellPos = mapFromInventoryGrid(entry.geometry().topLeft(), Pointi(14, 17));

        std::shared_ptr<GraphicsImage> pTexture = assets->getIcon(entry->GetIconName());

        signed int X_offset = itemOffset(pTexture->width());
        signed int Y_offset = itemOffset(pTexture->height());
        drawInventoryItem(cellPos + Pointi(X_offset, Y_offset), entry.get(), pTexture, markUnidentified);
    }
}

void CharacterUI_DrawPickedItemUnderlay(Vec2i gridOffset) {
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        // draw shadow of position
        Pointi mousePos = mouse->position();
        Pointi mouseOffset = mouse->pickedItemOffset;

        // this is a correction so that the shadow is drawn in the same place as the item
        // in the inventory grid, and that it is not drawn centered on the mouse cursor
        Pointi inventoryPos = mapToInventoryGrid(
            Pointi(mousePos.x + mouseOffset.x, mousePos.y + mouseOffset.y),
            gridOffset, &pParty->pPickedItem
        );
        Sizei itemSize = pParty->pPickedItem.inventorySize();

        render->FillRect(Recti(inventoryPos.x * 32 + gridOffset.x, inventoryPos.y * 32 + gridOffset.y, itemSize.w * 32, itemSize.h * 32), Color(96, 96, 96, 128));
    }
}

void GUIWindow_CharacterRecord::CharacterUI_SkillsTab_CreateButtons() {
    Skill skill;

    int buttons_count = 0;
    if (_skillButtonsCharacterId != -1) CharacterUI_ReleaseButtons();
    _skillButtonsCharacterId = pParty->activeCharacterIndex();
    for (GUIButton *pButton : pGUIWindow_CurrentMenu->vButtons) {
        if (pButton->msg == UIMSG_InventoryLeftClick) {
            savedInventoryLeftClickButtonRect = pButton->rect;
            pButton->rect = {};
        }
        buttons_count++;
    }
    int first_rows = 0;
    Character *curr_player = &pParty->activeCharacter();

    int uCurrFontHeght = assets->pFontLucida->GetHeight();
    int current_Y = 2 * uCurrFontHeght + 13;
    int width = 204;
    for (Skill skill : allWeaponSkills()) {
        if (curr_player->getSkillValue(skill).level()) {
            current_Y += uCurrFontHeght - 3;
            ++buttons_count;
            ++first_rows;
            unsigned skill_id = std::to_underlying(skill);
            pGUIWindow_CurrentMenu->CreateButton(fmt::format("CharacterSkills_Skill{}", skill_id), {24, current_Y}, {width, uCurrFontHeght - 3},
                                                 BUTTON_TYPE_SKILLS, skill_id | 0x8000, UIMSG_SkillUp, skill_id);
        }
    }
    if (!first_rows) current_Y += uCurrFontHeght - 3;
    current_Y += 2 * uCurrFontHeght - 6;
    for (Skill skill : allMagicSkills()) {
        if (curr_player->getSkillValue(skill).level() /*&& buttons_count < 15*/) {
            current_Y += uCurrFontHeght - 3;
            ++buttons_count;
            unsigned skill_id = std::to_underlying(skill);
            pGUIWindow_CurrentMenu->CreateButton(fmt::format("CharacterSkills_Skill{}", skill_id), {24, current_Y}, {width, uCurrFontHeght - 3},
                                                 BUTTON_TYPE_SKILLS, skill_id | 0x8000, UIMSG_SkillUp, skill_id);
        }
    }
    first_rows = 0;
    current_Y = 2 * uCurrFontHeght + 13;
    for (Skill skill : allArmorSkills()) {
        if (curr_player->getSkillValue(skill).level()) {
            current_Y += uCurrFontHeght - 3;
            ++buttons_count;
            ++first_rows;
            unsigned skill_id = std::to_underlying(skill);
            pGUIWindow_CurrentMenu->CreateButton(fmt::format("CharacterSkills_Skill{}", skill_id), {246, current_Y}, {width, uCurrFontHeght - 3},
                                                 BUTTON_TYPE_SKILLS, skill_id | 0x8000, UIMSG_SkillUp, skill_id);
        }
    }
    if (!first_rows) current_Y += uCurrFontHeght - 3;
    current_Y += 2 * uCurrFontHeght - 6;
    for (Skill skill : allMiscSkills()) {
        if (curr_player->getSkillValue(skill).level()) {
            current_Y += uCurrFontHeght - 3;
            ++buttons_count;
            unsigned skill_id = std::to_underlying(skill);
            pGUIWindow_CurrentMenu->CreateButton(fmt::format("CharacterSkills_Skill{}", skill_id), {246, current_Y}, {width, uCurrFontHeght - 3},
                                                 BUTTON_TYPE_SKILLS, skill_id | 0x8000, UIMSG_SkillUp, skill_id);
        }
    }
}

void GUIWindow_CharacterRecord::CharacterUI_StatsTab_Draw(Character *player) {
    render->DrawQuad2D(ui_character_stats_background, {8, 8});

    auto str1 =
        fmt::format("{::}{}\f00000\r180{}: {::}{}\f00000\n\n\n",
                    ui_character_header_text_color.tag(),
                    NameAndTitle(player->name, player->classType),
                    localization->str(LSTR_SKILL_POINTS),
                    player->uSkillPoints ? ui_character_bonus_text_color.tag() : ui_character_default_text_color.tag(),
                    player->uSkillPoints);
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, 18}, colorTable.White, str1, pGUIWindow_CurrentMenu->frameRect);

    // Left column
    auto formatLeftCol = [] (LstrId lstr, int current, int max) {
        Color color16 = UI_GetHealthManaAndOtherQualitiesStringColor(current, max);
        if (max < 1000) {
            return fmt::format("{}{::}\r424{}\f00000 /\t185{}\n", localization->str(lstr), color16.tag(), current, max);
        } else {
            return fmt::format("{}{::}\r388{}\f00000 / {}\n", localization->str(lstr), color16.tag(), current, max);
        }
    };

    int pY = 53;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_MIGHT, player->GetActualMight(), player->GetBaseMight()), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_INTELLECT, player->GetActualIntelligence(), player->GetBaseIntelligence()), pGUIWindow_CurrentMenu->frameRect);
    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_PERSONALITY, player->GetActualPersonality(), player->GetBasePersonality()), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_ENDURANCE, player->GetActualEndurance(), player->GetBaseEndurance()), pGUIWindow_CurrentMenu->frameRect);
    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_ACCURACY, player->GetActualAccuracy(), player->GetBaseAccuracy()), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_SPEED, player->GetActualSpeed(), player->GetBaseSpeed()), pGUIWindow_CurrentMenu->frameRect);
    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_LUCK, player->GetActualLuck(), player->GetBaseLuck()), pGUIWindow_CurrentMenu->frameRect);

    pY += 2 * assets->pFontArrus->GetHeight() + 5;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_HIT_POINTS, player->health, player->GetMaxHealth()), pGUIWindow_CurrentMenu->frameRect);
    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_SPELL_POINTS, player->mana, player->GetMaxMana()), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {26, pY}, colorTable.White,
                                     formatLeftCol(LSTR_ARMOR_CLASS, player->GetActualAC(), player->GetBaseAC()), pGUIWindow_CurrentMenu->frameRect);
    pY += 2 * assets->pFontArrus->GetHeight() - 2;
    auto str12 =
        fmt::format("{}: {::}{}\n",
                     localization->str(LSTR_CONDITION),
                     GetConditionDrawColor(player->GetMajorConditionIdx()).tag(),
                     localization->characterConditionName(player->GetMajorConditionIdx()));
    pGUIWindow_CurrentMenu->DrawTextInRect(assets->pFontArrus.get(), {26, pY}, colorTable.White, str12, 226, 0);

    pY += assets->pFontArrus->GetHeight() + -1;
    std::string spellName = localization->str(LSTR_NONE);
    if (player->uQuickSpell != SPELL_NONE)
        spellName = pSpellStats->pInfos[player->uQuickSpell].pShortName;
    auto str13 = fmt::format("{}: {}", localization->str(LSTR_QUICK_SPELL), spellName);
    pGUIWindow_CurrentMenu->DrawTextInRect(assets->pFontArrus.get(), {26, pY}, colorTable.White, str13, 226, 0);

    // Right column
    auto formatRightCol = [] (LstrId lstr, int current, int max, bool immune = false) {
        Color color16 = UI_GetHealthManaAndOtherQualitiesStringColor(current, max);
        if (immune) {
            return fmt::format("{}{::}\r180{}\n", localization->str(lstr), color16.tag(), localization->str(LSTR_IMMUNE));
        } else if (current < 100 && max < 100) {
            return fmt::format("{}{::}\t110{}\f00000 / {}\n", localization->str(lstr), color16.tag(), current, max);
        } else {
            return fmt::format("{}{::}\r180{}\f00000 / {}\n", localization->str(lstr), color16.tag(), current, max);
        }
    };

    pY = 50;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White,
                                     formatRightCol(LSTR_AGE, player->GetActualAge(), player->GetBaseAge()), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White,
                                     formatRightCol(LSTR_LEVEL, player->GetActualLevel(), player->GetBaseLevel()), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    auto str16 =
        fmt::format("{}\r180{::}{}\f00000\n\n",
                    localization->str(player->experience <= 9999999 ? LSTR_EXPERIENCE : LSTR_EXP),
                    player->GetExperienceDisplayColor().tag(), player->experience);
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White, str16, pGUIWindow_CurrentMenu->frameRect);

    pY += 2 * assets->pFontArrus->GetHeight();
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White,
                                     fmt::format("{}\t100{:+}\n", localization->str(LSTR_ATTACK), player->GetActualAttack(false)), pGUIWindow_CurrentMenu->frameRect);
    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White,
                                     fmt::format("{}\t100 {}\n", localization->str(LSTR_DAMAGE), player->GetMeleeDamageString()), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White,
                                     fmt::format("{}\t100{:+}\n", localization->str(LSTR_SHOOT), player->GetRangedAttack()), pGUIWindow_CurrentMenu->frameRect);
    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White,
                                     fmt::format("{}\t100 {}\n\n", localization->str(LSTR_DAMAGE), player->GetRangedDamageString()), pGUIWindow_CurrentMenu->frameRect);

    auto formatResistance = [&] (LstrId lstr, DamageType damageType) {
        Attribute resistance = *resistanceForDamageType(damageType);
        return formatRightCol(lstr, player->GetActualResistance(resistance), player->GetBaseResistance(resistance), player->isImmuneTo(damageType));
    };

    pY += 2 * assets->pFontArrus->GetHeight() - 4;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White, formatResistance(LSTR_FIRE, DAMAGE_FIRE), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White, formatResistance(LSTR_AIR, DAMAGE_AIR), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White, formatResistance(LSTR_WATER, DAMAGE_WATER), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White, formatResistance(LSTR_EARTH, DAMAGE_EARTH), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White, formatResistance(LSTR_MIND, DAMAGE_MIND), pGUIWindow_CurrentMenu->frameRect);

    pY += assets->pFontArrus->GetHeight() - 2;
    GUIWindow::DrawText(assets->pFontArrus.get(), {266, pY}, colorTable.White, formatResistance(LSTR_BODY, DAMAGE_BODY), pGUIWindow_CurrentMenu->frameRect);
}

void GUIWindow_CharacterRecord::fillAwardsData() {
    Character *pPlayer = &pParty->activeCharacter();

    _awardsCharacterId = pParty->activeCharacterIndex();
    _startAwardElem = 0;
    _scrollableAwardSteps = 0;
    _awardLimitReached = false;

    _achievedAwardsList.clear();
    for (AwardId awardId : allAwards())
        if (pPlayer->_achievedAwardsBits[awardId] && !pAwards[awardId].pText.empty())
            _achievedAwardsList.push_back(awardId);

    std::stable_sort(_achievedAwardsList.begin(), _achievedAwardsList.end(), [&] (AwardId a, AwardId b) { return pAwards[a].uPriority < pAwards[b].uPriority; });

    Recti window(12, 48, 424, 290);
    int y = 0;

    for (int i = (_achievedAwardsList.size() - 1); i >= 0; --i) {
        std::string str = getAchievedAwardsString(i);

        y += assets->pFontArrus->CalcTextHeight(str, window.w, 0) + 8;
        if (y > window.h) {
            _scrollableAwardSteps = i + 2;
            break;
        }
    }
}

//----- (00468F8A) --------------------------------------------------------
void OnPaperdollLeftClick() {
    int mousex = mouse->position().x;
    int mousey = mouse->position().y;

    static constexpr int RingsX[6] = {0x1EA, 0x21A, 0x248, 0x1EA, 0x21A, 0x248};
    static constexpr int RingsY[6] = {0x0CA, 0x0CA, 0x0CA, 0x0FA, 0x0FA, 0x0FA};

    static constexpr int glovex = 586;
    static constexpr int glovey = 88;

    static constexpr int amuletx = 493;
    static constexpr int amulety = 91;

    int cellSize = 32;
    ItemSlot pos = ITEM_SLOT_INVALID;

    Skill pSkillType = SKILL_INVALID;

    ItemType pEquipType = ITEM_TYPE_INVALID;
    CastSpellInfo *pSpellInfo;

    InventoryEntry twohandedequip;
    Item _this;
    _this.Reset();
    InventoryEntry mainhandequip = pParty->activeCharacter().inventory.entry(ITEM_SLOT_MAIN_HAND);
    InventoryEntry shieldequip = pParty->activeCharacter().inventory.entry(ITEM_SLOT_OFF_HAND);

    if (mainhandequip && mainhandequip->type() == ITEM_TYPE_TWO_HANDED)
        twohandedequip = mainhandequip;

    ItemId pickeditem = pParty->pPickedItem.itemId;

    if (pParty->pPickedItem.itemId != ITEM_NULL) { // hold item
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

        if (!pParty->activeCharacter().CanEquip_RaceAndAlignmentCheck(pickeditem)) { // special item checks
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
                if (!pParty->activeCharacter().HasSkill(pSkillType)) { // hasnt got the skill to use that
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }

                if (pParty->activeCharacter().hasUnderwaterSuitEquipped() && (pEquipType != ITEM_TYPE_ARMOUR || engine->IsUnderwater())) { // cant put anything on wearing wetsuit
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
                if (pParty->activeCharacter().hasUnderwaterSuitEquipped()) { // cant put anything
                                                                             // on wearing wetsuit
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }

                if (!bRingsShownInCharScreen) { // rings not displayd
                    for (ItemSlot equippos : allRingSlots()) {
                        if (pParty->activeCharacter().inventory.canEquip(equippos)) {
                            pParty->activeCharacter().inventory.equip(equippos, pParty->takeHoldingItem());
                            return;
                        }
                    }

                    // cant fit rings so swap out
                    InventoryEntry freeslot = pParty->activeCharacter().inventory.entry(ITEM_SLOT_RING6); // slot of last ring
                    if (!freeslot) {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }

                    Item tmp = pParty->activeCharacter().inventory.take(freeslot);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_RING6, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                    return;

                } else { // rings displayed if in ring area
                    for (int i = 0; i < 6; ++i) {
                        if (mousex >= RingsX[i] &&
                            mousex <= (RingsX[i] + cellSize) &&
                            mousey >= RingsY[i] &&
                            mousey <= (RingsY[i] + cellSize)) { // check against ring slots
                            pos = ringSlot(i);
                        }
                    }

                    if (pos != ITEM_SLOT_INVALID) { // we have a position to aim for
                        InventoryEntry entry = pParty->activeCharacter().inventory.entry(pos);
                        if (!entry) { // no item in slot so just drop
                            if (pParty->activeCharacter().inventory.canEquip(pos)) { // drop ring into free space
                                pParty->activeCharacter().inventory.equip(pos, pParty->takeHoldingItem());
                                return;
                            }
                        } else { // item so swap out
                            Item tmp = pParty->activeCharacter().inventory.take(entry);
                            pParty->activeCharacter().inventory.equip(pos, pParty->takeHoldingItem());
                            pParty->setHoldingItem(tmp);
                            return;
                        }
                    } else { // not click on right area so exit
                        return;
                    }

                    return; // shouldnt get here but in case??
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
                    if (mouse->position().x >= 560) {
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
                useHeldItem(pParty->activeCharacterIndex());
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

    } else { // z picking as before
        int v34 = equipmentHitMap.query(mouse->position(), -1);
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

void GUIWindow_CharacterRecord::CharacterUI_ReleaseButtons() {
    if (_skillButtonsCharacterId != -1) {
        _skillButtonsCharacterId = -1;
        std::vector<GUIButton*> to_delete;
        for (GUIButton *pButton : pGUIWindow_CurrentMenu->vButtons)
            if (pButton->uData & 0x8000)
                to_delete.push_back(pButton);
        for (GUIButton *pButton : to_delete)
            pButton->Release();
        for (GUIButton *pButton : pGUIWindow_CurrentMenu->vButtons)
            if (pButton->msg == UIMSG_InventoryLeftClick)
                pButton->rect = savedInventoryLeftClickButtonRect;
    }
}
