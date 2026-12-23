#include "Arcomage.h"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Data/HouseEnumFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/AssetsManager.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UiPresentation.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"


#include "Utility/IndexedArray.h"

void SetStartConditions();
void SetStartGameData();
void FillPlayerDeck();
void InitalHandsFill();
void GetNextCardFromDeck(int player_num);
int GetEmptyCardSlotIndex(int player_num);
void IncreaseResourcesInTurn(int player_num);
void TurnChange();
bool IsGameOver();
int CalculateCardPower(ArcomagePlayer *player, ArcomagePlayer *enemy,
                       ArcomageCard *pCard, int mastery);
void DrawGameUI();
void DrawSparks();
void DrawRectanglesForText();
void DrawPlayersText();
void DrawPlayerLevels(std::string_view str, Pointi *pXY);
void DrawBricksCount(std::string_view str, Pointi *pXY);
void DrawGemsCount(std::string_view str, Pointi *pXY);
void DrawBeastsCount(std::string_view str, Pointi *pXY);
void DrawPlayersTowers();
void DrawPlayersWall();
void DrawCards();
void DrawCardAnimation(int animation_stage);
int GetPlayerHandCardCount(int player_num);
int DrawCardsRectangles(int player_num);
bool DiscardCard(int player_num, int card_slot_index);
bool PlayCard(int player_num, int card_slot_num);
bool CanCardBePlayed(int player_num, int hand_card_indx);
void ApplyCardToPlayer(int player_num, int uCardID);
int new_explosion_effect(Pointi *startXY, int effect_value);
int ApplyDamageToBuildings(int player_num, int damage);
void GameResultsApply();

void am_DrawText(std::string_view str, Pointi *pXY);
void DrawRect(Recti *pRect, Color uColor, char bSolidFill);

struct ArcomageStartConditions {
    int16_t max_tower;
    int16_t max_resources;
    int16_t tower_height;
    int16_t wall_height;
    int16_t quarry_level;
    int16_t magic_level;
    int16_t zoo_level;
    int16_t bricks_amount;
    int16_t gems_amount;
    int16_t beasts_amount;
    int mastery_lvl;
};

IndexedArray<ArcomageStartConditions, HOUSE_FIRST_ARCOMAGE_TAVERN, HOUSE_LAST_ARCOMAGE_TAVERN> start_conditions = {
    {HOUSE_TAVERN_HARMONDALE,       {30, 100, 15, 5, 2, 2, 2, 10, 10, 10, 0}},
    {HOUSE_TAVERN_ERATHIA,          {50, 150, 20, 5, 2, 2, 2, 5, 5, 5, 1}},
    {HOUSE_TAVERN_TULAREAN_FOREST,  {50, 150, 20, 5, 2, 2, 2, 5, 5, 5, 2}},
    {HOUSE_TAVERN_DEYJA,            {75, 200, 25, 10, 3, 3, 3, 5, 5, 5, 2}},
    {HOUSE_TAVERN_BRACADA_DESERT,   {75, 200, 20, 10, 3, 3, 3, 5, 5, 5, 1}},
    {HOUSE_TAVERN_CELESTE,          {100, 300, 30, 15, 4, 4, 4, 10, 10, 10, 1}},
    {HOUSE_TAVERN_PIT,              {100, 300, 30, 15, 4, 4, 4, 10, 10, 10, 2}},
    {HOUSE_TAVERN_EVENMORN_ISLAND,  {150, 400, 20, 10, 5, 5, 5, 25, 25, 25, 0}},
    {HOUSE_TAVERN_MOUNT_NIGHON,     {200, 500, 20, 10, 1, 1, 1, 15, 15, 15, 2}},
    {HOUSE_TAVERN_BARROW_DOWNS,     {100, 300, 20, 50, 1, 1, 5, 5, 5, 25, 0}},
    {HOUSE_TAVERN_TATALIA,          {125, 350, 10, 20, 3, 1, 2, 15, 5, 10, 2}},
    {HOUSE_TAVERN_AVLEE,            {125, 350, 10, 20, 3, 1, 2, 15, 5, 10, 1}},
    {HOUSE_TAVERN_STONE_CITY,       {100, 300, 50, 50, 5, 3, 5, 20, 10, 20, 0}}
};

constexpr auto SIG_MEMALOC = 0x67707274;  // memory allocated;
constexpr auto SIG_MEMFREE = 0x78787878;  // memory free;

ArcomageGame *pArcomageGame = new ArcomageGame;

std::array<ArcomagePlayer, 2> am_Players;
std::array<AcromageCardOnTable, 10> shown_cards;
std::array<am_effects_struct, 10> am_effects_array;

ArcomageDeck playDeck;
ArcomageDeck deckMaster;

struct am_ai_cardpowerstruct {
    int slot_index;
    int card_power;
};

am_ai_cardpowerstruct cards_power[10];

bool Player_Gets_First_Turn = true;  // who starts the game
bool Player_Cards_Shift = true;  // shifts the cards round at the bottom of the screen so they arent all level
char use_start_bonus = 1;

int start_tower_height;
int start_wall_height;
int start_quarry_level;
int start_magic_level;
int start_zoo_level;

int start_bricks_amount;
int start_gems_amount;
int start_beasts_amount;

int minimum_cards_at_hand = 5;
int quarry_bonus = 1;  // acts as effective min level
int magic_bonus = 1;
int zoo_bonus = 1;

int max_tower_height = 50;
int max_resources_amount = 100;

int opponent_mastery = 1;
char opponents_turn;
char See_Opponents_Cards = 0;
int current_player_num; // 0 human 1 ai

char need_to_discard_card;

bool mouseControl = true;
int current_card_slot_index; // currently hovered/selected card slot index for human player, -1 if not hovering any card slot
int played_card_id;
int discarded_card_id;

int deck_walk_index;

int num_cards_to_discard;
int num_actions_left;

Pointi anim_card_spd_drawncard;  // anim card speed draw from deck
Pointi anim_card_pos_drawncard;  // anim card pos draw from deck
Pointi anim_card_spd_playdiscard;  // anim card speeds   play/discard
Pointi anim_card_pos_playdiscard;  // anim card posisiotn play/discard

int animation_stage; // Of the card being played or discarded, counts down from 20.
char drawn_card_anim_start;
int drawn_card_anim_cnt;
int drawn_card_slot_index;
char playdiscard_anim_start;
char hide_card_anim_start;
char hide_card_anim_runnning;
int hide_card_anim_count;

static bool isTurnPhase(ArcomagePhase phase) {
    return phase == ARCOMAGE_PLAYER_TURN || phase == ARCOMAGE_ANIMATION || phase == ARCOMAGE_OPPONENT_TURN;
}

/**
 * Discards the lit card while the hand is over the limit, which the play input does too.
 */
static void discardOverLimit() {
    if (DiscardCard(current_player_num, current_card_slot_index)) {
        if (hide_card_anim_start) hide_card_anim_runnning = 1;
        if (num_cards_to_discard > 0) {
            --num_cards_to_discard;
            need_to_discard_card = (GetPlayerHandCardCount(current_player_num) > minimum_cards_at_hand);
        }
        playdiscard_anim_start = 1;
    }
}

/**
 * What the play key and the left button do: play the lit card on the player's turn, or discard it while the hand is
 * over the limit, or leave the game over screen.
 */
static void playLitCard() {
    pArcomageGame->_inputTaken = true;
    if (pArcomageGame->_phase == ARCOMAGE_GAME_OVER) {
        pArcomageGame->_phase = ARCOMAGE_FINISHED;
    } else if (pArcomageGame->_phase == ARCOMAGE_PLAYER_TURN) {
        if (need_to_discard_card) {
            // any mouse - try and discard
            discardOverLimit();
        } else if (PlayCard(current_player_num, current_card_slot_index)) {
            // try and play card
            playdiscard_anim_start = 1;
            if (hide_card_anim_start) hide_card_anim_runnning = 1;
        }
    }
}

/**
 * What the discard key and the right button do: discard the lit card on the player's turn, or leave the game over
 * screen.
 */
static void discardLitCard() {
    pArcomageGame->_inputTaken = true;
    if (pArcomageGame->_phase == ARCOMAGE_GAME_OVER) {
        pArcomageGame->_phase = ARCOMAGE_FINISHED;
    } else if (pArcomageGame->_phase == ARCOMAGE_PLAYER_TURN) {
        if (need_to_discard_card) {
            discardOverLimit();
        } else if (DiscardCard(current_player_num, current_card_slot_index)) {
            // try and discard card
            playdiscard_anim_start = 1;
            if (hide_card_anim_start) hide_card_anim_runnning = 1;
        }
    }
}

/**
 * What Escape does: ask whether to resign, resign when asked already, or leave the game over screen.
 */
static void escapeGame() {
    pArcomageGame->_inputTaken = true;
    if (pArcomageGame->_phase == ARCOMAGE_GAME_OVER) {
        pArcomageGame->_phase = ARCOMAGE_FINISHED;
    } else if (isTurnPhase(pArcomageGame->_phase)) {
        if (pArcomageGame->_checkExit == 1) {
            pArcomageGame->_gameOver = 1;
            pArcomageGame->_gameWinner = 2;
            pArcomageGame->_victoryType = -2;
            pArcomageGame->_forceExit = 1;
        } else {
            pArcomageGame->_checkExit = 1;
        }
    }
}

static void selectCardToLeft() {
    pArcomageGame->_inputTaken = true;
    if (!isTurnPhase(pArcomageGame->_phase))
        return;
    int maxIndex = GetPlayerHandCardCount(0) - 1;
    if (current_card_slot_index <= 0) {
        current_card_slot_index = maxIndex;
    } else {
        current_card_slot_index--;
    }
}

static void selectCardToRight() {
    pArcomageGame->_inputTaken = true;
    if (!isTurnPhase(pArcomageGame->_phase))
        return;
    int maxIndex = GetPlayerHandCardCount(0) - 1;
    if (current_card_slot_index == -1 || current_card_slot_index >= maxIndex) {
        current_card_slot_index = 0;
    } else {
        current_card_slot_index++;
    }
}

explosion_effect_struct *explosion_effect_struct::New() {
    explosion_effect_struct *v2 = (explosion_effect_struct *)malloc(sizeof(explosion_effect_struct));
    v2->mem_signature = SIG_MEMALOC;
    v2->remaining_sparks_to_init = 0;
    v2->prev_init_overflow = 0;
    v2->effect_active = 0;
    v2->params_filled = 0;

    return v2;
}

int explosion_effect_struct::Free() {
    if (this->mem_signature == SIG_MEMALOC) {
        this->mem_signature = SIG_MEMFREE;
        free(this);
        return 0;
    }

    return 2;
}

int explosion_effect_struct::StartFill(effect_params_struct *params) {
    // fill effect params;
    if (this->mem_signature == SIG_MEMALOC) {
        this->spark_array_size = params->spark_array_size;
        this->start_x_min = params->effect_area.x;
        this->start_x_max = params->effect_area.x + params->effect_area.w;
        this->start_y_min = params->effect_area.y;
        this->start_y_max = params->effect_area.y + params->effect_area.h;
        this->unused_param_1 = params->unused_param_1;
        this->unused_param_2 = params->unused_param_2;
        this->unused_param_3 = params->unused_param_3;
        this->gravity = params->gravity_acc;
        this->num_init_per_cycle = params->create_per_frame;
        this->unused_acc_1 = (int)(params->unused_acc_1 * 65536.0);
        this->unused_acc_1 = (int)(params->unused_acc_1 * 65536.0);
        this->min_lifespan = params->min_lifespan;
        this->max_lifespan = params->max_lifespan;
        this->spark_array_ptr = params->sparks_array;
        this->params_filled = 1;
        return 0;
    }

    return 2;
}

int explosion_effect_struct::Clear(char stop_init, char wipe) {
    if (mem_signature == SIG_MEMALOC) {
        if (stop_init) {
            remaining_sparks_to_init = 0;
            prev_init_overflow = 0;
        }
        if (params_filled && wipe) {
            for (int i = 0; i < spark_array_size; ++i) spark_array_ptr[i].spark_remaining_life = 0;
            effect_active = 0;
        }
        return 0;
    }

    return 2;
}

int explosion_effect_struct::UpdateEffect() {
    if (this->mem_signature != SIG_MEMALOC) return 2;

    // calculate how many sparks to initiate
    int total_to_init = 0;
    if (this->remaining_sparks_to_init > 0) {
        total_to_init = this->prev_init_overflow + this->num_init_per_cycle;
         if (total_to_init > this->remaining_sparks_to_init)
             total_to_init = this->remaining_sparks_to_init;
    }

    // if sparks left to initiate or effect is still active
    if (total_to_init >= 1 || this->effect_active) {
        bool active_check = 0;
        spark_point_struct *spark_ptr = this->spark_array_ptr;

        // cycle through array
        for (int v21 = this->spark_array_size; v21; v21--) {
            // spark alive so update
            if (spark_ptr->spark_remaining_life > 0) {
                // reduce spark life
                --spark_ptr->spark_remaining_life;

                // update x pos
                spark_ptr->spark_x_pos += spark_ptr->spark_x_speed;
                spark_ptr->spark_position.x = static_cast<int> (spark_ptr->spark_x_pos);

                // update y pos
                spark_ptr->spark_y_speed += this->gravity;
                spark_ptr->spark_y_pos += spark_ptr->spark_y_speed;
                spark_ptr->spark_position.y = static_cast<int> (spark_ptr->spark_y_pos);

                // set effect still active
                active_check = 1;
            } else {
                if (total_to_init >= 1.0) {
                    // spark dead - initialze new spark
                    spark_ptr->spark_remaining_life = vrng->randomInSegment(this->min_lifespan, this->max_lifespan);
                    spark_ptr->spark_x_speed = static_cast<float> (vrng->random(17) - 8);
                    spark_ptr->spark_y_speed = static_cast<float> (vrng->random(17) - 8);
                    spark_ptr->spark_x_pos = static_cast<float> (vrng->randomInSegment(this->start_x_min, (this->start_x_max - 1)));
                    spark_ptr->spark_position.x = static_cast<int> (spark_ptr->spark_x_pos);
                    spark_ptr->spark_y_pos = static_cast<float> (vrng->randomInSegment((this->start_y_min - 1), this->start_y_max));
                    spark_ptr->spark_position.y = static_cast<int> (spark_ptr->spark_y_pos);
                    --this->remaining_sparks_to_init;
                    --total_to_init;

                    // set effect still active
                    active_check = 1;
                }
            }
            ++spark_ptr;
        }

        this->effect_active = active_check;
        this->prev_init_overflow = total_to_init;
    }
    return 0;
}

int explosion_effect_struct::IsEffectActive() {
    // returns 2 if effect still active - 0/1/3 otherwise
    if (mem_signature == SIG_MEMALOC) {
        if (remaining_sparks_to_init <= 0) {
            return effect_active != 0 ? 2 : 0;
        } else {
            return 1;
        }
    }

    return 3;
}

int new_explosion_effect(Pointi *startXY, int effect_value) {
    // find first empty effect slot
    size_t arr_slot = 0;
    for (arr_slot = 0; arr_slot < am_effects_array.size(); arr_slot++) {
        if (am_effects_array[arr_slot].have_effect) {
            if (am_effects_array[arr_slot].explosion_eff->IsEffectActive() == 0) {
                am_effects_array[arr_slot].have_effect = 0;
                break;
            }
        } else {
            break;
        }
        if (arr_slot == am_effects_array.size() - 1) return 2;
    }

    // set slot active and effect colour
    am_effects_array[arr_slot].have_effect = 1;
    if (effect_value <= 0) {
        am_effects_array[arr_slot].effect_sign = 0;
        effect_value = -effect_value;
    } else {
        am_effects_array[arr_slot].effect_sign = 1;
    }

    // fill effect params
    am_effects_array[arr_slot].eff_params.effect_area.x = startXY->x - 20;
    am_effects_array[arr_slot].eff_params.effect_area.w = 40;
    am_effects_array[arr_slot].eff_params.effect_area.y = startXY->y - 20;
    am_effects_array[arr_slot].eff_params.effect_area.h = 40;
    am_effects_array[arr_slot].eff_params.unused_param_1 = -60;
    am_effects_array[arr_slot].eff_params.unused_param_2 = 60;
    am_effects_array[arr_slot].eff_params.unused_param_3 = 180;
    am_effects_array[arr_slot].eff_params.gravity_acc = 0.5;
    am_effects_array[arr_slot].eff_params.spark_array_size = 150;
    am_effects_array[arr_slot].eff_params.create_per_frame = 50;
    am_effects_array[arr_slot].eff_params.unused_acc_1 = 3.0;
    am_effects_array[arr_slot].eff_params.unused_acc_1 = 8.0;
    am_effects_array[arr_slot].eff_params.min_lifespan = 5;
    am_effects_array[arr_slot].eff_params.max_lifespan = 15;
    am_effects_array[arr_slot].eff_params.sparks_array = am_effects_array[arr_slot].effect_sparks.data();

    // fill explosion struct
    explosion_effect_struct *explos = am_effects_array[arr_slot].explosion_eff;
    if ((explos->StartFill(&am_effects_array[arr_slot].eff_params)) == 2) return 2;
    if (!explos->params_filled) return 3;
    if (10 * effect_value > 150) effect_value = 15;
    explos->remaining_sparks_to_init = 10 * effect_value;
    explos->prev_init_overflow = 0;
    explos->effect_active = 0;

    // unused parameters
    explos->unused_param_4 = 0;
    explos->unused_param_6 = 0;
    explos->unused_param_5 = 0;
    explos->unused_param_7 = 0;

    // wipe spark array
    for (int i = 0; i < explos->spark_array_size; ++i) explos->spark_array_ptr[i].spark_remaining_life = 0;

    return 0;
}

void DrawSparks() {
    Recti screen(Pointi(), LEGACY_UI_SIZE);
    Color rgb_pixel_color;

    for (size_t i = 0; i < am_effects_array.size(); ++i) {
        if (am_effects_array[i].have_effect && (am_effects_array[i].explosion_eff->IsEffectActive() == 2)) {
            // set the pixel color
            rgb_pixel_color = colorTable.Green;
            if (!am_effects_array[i].effect_sign) rgb_pixel_color = colorTable.Red;

            // draw sparks
            for (size_t j = 0; j < am_effects_array[i].effect_sparks.size(); ++j) {
                if (am_effects_array[i].effect_sparks[j].spark_remaining_life > 0) {
                    if (screen.contains(am_effects_array[i].effect_sparks[j].spark_position)) {
                        if (j % 2) {
                            // draw single pixel
                            render->FillRect(Recti(am_effects_array[i].effect_sparks[j].spark_position.x,
                                am_effects_array[i].effect_sparks[j].spark_position.y, 1, 1), rgb_pixel_color);
                        } else {
                            // draw square
                            render->FillRect(Recti(am_effects_array[i].effect_sparks[j].spark_position.x,
                                am_effects_array[i].effect_sparks[j].spark_position.y, 2, 2), rgb_pixel_color);
                        }
                    }
                }
            }
        }
    }
}

void ArcomageGame::playSound(int event_id) {
    SoundId play_sound_id;

    switch (event_id) {
        case 40:
        case 43:
        case 46:
            play_sound_id = SOUND_bricks_down;
            break;
        case 39:
        case 41:
        case 42:
        case 44:
        case 45:
        case 47:
            play_sound_id = SOUND_bricks_up;
            break;
        case 0:
        case 12:
        case 14:
        case 15:
        case 16:
        case 48:
        case 50:
        case 53:
            play_sound_id = SOUND_damage;
            break;
        case 21:
        case 22:
        case 23:
            play_sound_id = SOUND_deal;
            break;
        case 56:
            play_sound_id = SOUND_defeat;
            break;
        case 31:
        case 34:
        case 37:
            play_sound_id = SOUND_querry_up;
            break;
        case 1:
        case 30:
        case 32:
        case 33:
        case 35:
        case 36:
        case 38:
            play_sound_id = SOUND_querry_down;
            break;
        case 20:
            play_sound_id = SOUND_shuffle;
            break;
        case 3:
            play_sound_id = SOUND_title;
            break;
        case 52:
        case 54:
            play_sound_id = SOUND_tower_up;
            break;
        case 10:
        case 11:
        case 13:
            play_sound_id = SOUND_typing;
            break;
        case 55:
            play_sound_id = SOUND_victory;
            break;
        case 49:
        case 51:
            play_sound_id = SOUND_wall_up;
            break;
        default:
            return;
    }
    pAudioPlayer->playSound(play_sound_id, SOUND_MODE_UI);
}

bool ArcomageGame::LoadSprites() {
    // load layout sprite
    pArcomageGame->pSprites = assets->getIcon("sprites.pcx");
    return true;
}

int CalculateCardPower(ArcomagePlayer *player, ArcomagePlayer *enemy,
                       ArcomageCard *pCard, int mastery) {
    enum class V_IND {
        P_TOWER_M10,
        P_WALL_M10,
        E_TOWER,
        E_WALL,
        E_BUILDINGS,
        E_QUARRY,
        E_MAGIC,
        E_ZOO,
        E_RES
    };
    using enum V_IND;

    // mastery coeffs
    // base mastery focus on growing walls + tower
    // second level high priority on resource gen
    static constexpr IndexedArray<std::array<int, 2>, P_TOWER_M10, E_RES> mastery_coeff = {
        {P_TOWER_M10,   {{10, 5}}},
        {P_WALL_M10,    {{2, 1}}},
        {E_TOWER,       {{1, 10}}},
        {E_WALL,        {{1, 3}}},
        {E_BUILDINGS,   {{1, 7}}},
        {E_QUARRY,      {{1, 5}}},
        {E_MAGIC,       {{1, 40}}},
        {E_ZOO,         {{1, 40}}},
        {E_RES,         {{1, 2}}}
    };

    int card_power = 0;
    int element_power = 0;

    if (pCard->to_player_tower == 99 || pCard->to_pl_enm_tower == 99 ||
        pCard->to_player_tower2 == 99 || pCard->to_pl_enm_tower2 == 99) {
        element_power = enemy->tower_height - player->tower_height;
    } else {
        element_power = pCard->to_player_tower + pCard->to_pl_enm_tower +
                        pCard->to_player_tower2 + pCard->to_pl_enm_tower2;
    }

    if (player->tower_height >= 10) {
        card_power += mastery_coeff[P_TOWER_M10][mastery] * element_power;
    } else {
        card_power += 20 * element_power;
    }

    if (pCard->to_player_wall == 99 || pCard->to_pl_enm_wall == 99 ||
        pCard->to_player_wall2 == 99 || pCard->to_pl_enm_wall2 == 99) {
        element_power = enemy->wall_height - player->wall_height;
    } else {
        element_power = pCard->to_player_wall + pCard->to_pl_enm_wall +
                        pCard->to_player_wall2 + pCard->to_pl_enm_wall2;
    }

    if (player->wall_height >= 10) {
        card_power += mastery_coeff[P_WALL_M10][mastery] * element_power;  // 1
    } else {
        card_power += 5 * element_power;
    }

    card_power +=
        7 * (pCard->to_player_buildings + pCard->to_pl_enm_buildings +
             pCard->to_player_buildings2 + pCard->to_pl_enm_buildings2);

    if (pCard->to_player_quarry_lvl == 99 ||
        pCard->to_pl_enm_quarry_lvl == 99 ||
        pCard->to_player_quarry_lvl2 == 99 ||
        pCard->to_pl_enm_quarry_lvl2 == 99) {
        element_power = enemy->quarry_level - player->quarry_level;
    } else {
        element_power =
            pCard->to_player_quarry_lvl + pCard->to_pl_enm_quarry_lvl +
            pCard->to_player_quarry_lvl2 + pCard->to_pl_enm_quarry_lvl;
    }

    card_power += 40 * element_power;

    if (pCard->to_player_magic_lvl == 99 || pCard->to_pl_enm_magic_lvl == 99 ||
        pCard->to_player_magic_lvl2 == 99 ||
        pCard->to_pl_enm_magic_lvl2 == 99) {
        element_power = enemy->magic_level - player->magic_level;
    } else {
        element_power =
            pCard->to_player_magic_lvl + pCard->to_pl_enm_magic_lvl +
            pCard->to_player_magic_lvl2 + pCard->to_pl_enm_magic_lvl2;
    }
    card_power += 40 * element_power;

    if (pCard->to_player_zoo_lvl == 99 || pCard->to_pl_enm_zoo_lvl == 99 ||
        pCard->to_player_zoo_lvl2 == 99 || pCard->to_pl_enm_zoo_lvl2 == 99) {
        element_power = enemy->zoo_level - player->zoo_level;
    } else {
        element_power = pCard->to_player_zoo_lvl + pCard->to_pl_enm_zoo_lvl +
                        pCard->to_player_zoo_lvl2 + pCard->to_pl_enm_zoo_lvl2;
    }
    card_power += 40 * element_power;

    if (pCard->to_player_bricks == 99 || pCard->to_pl_enm_bricks == 99 ||
        pCard->to_player_bricks2 == 99 || pCard->to_pl_enm_bricks2 == 99) {
        element_power = enemy->resource_bricks - player->resource_bricks;
    } else {
        element_power = pCard->to_player_bricks + pCard->to_pl_enm_bricks +
                        pCard->to_player_bricks2 + pCard->to_pl_enm_bricks2;
    }
    card_power += 2 * element_power;

    if (pCard->to_player_gems == 99 || pCard->to_pl_enm_gems == 99 ||
        pCard->to_player_gems2 == 99 || pCard->to_pl_enm_gems2 == 99) {
        element_power = enemy->resource_gems - player->resource_gems;
    } else {
        element_power = pCard->to_player_gems + pCard->to_pl_enm_gems +
                        pCard->to_player_gems2 + pCard->to_pl_enm_gems2;
    }
    card_power += 2 * element_power;

    if (pCard->to_player_beasts == 99 || pCard->to_pl_enm_beasts == 99 ||
        pCard->to_player_beasts2 == 99 || pCard->to_pl_enm_beasts2 == 99) {
        element_power = enemy->resource_beasts - player->resource_beasts;
    } else {
        element_power = pCard->to_player_beasts + pCard->to_pl_enm_beasts +
                        pCard->to_player_beasts2 + pCard->to_pl_enm_beasts2;
    }
    card_power += 2 * element_power;

    if (pCard->to_enemy_tower == 99 || pCard->to_enemy_tower2 == 99) {
        element_power = player->tower_height - enemy->tower_height;
    } else {
        element_power = -(pCard->to_enemy_tower + pCard->to_enemy_tower2);
    }
    card_power += mastery_coeff[E_TOWER][mastery] * element_power;

    if (pCard->to_enemy_wall == 99 || pCard->to_enemy_wall2 == 99) {
        element_power = player->wall_height - enemy->wall_height;
    } else {
        element_power = -(pCard->to_enemy_wall + pCard->to_enemy_wall2);
    }
    card_power += mastery_coeff[E_WALL][mastery] * element_power;

    card_power -= mastery_coeff[E_BUILDINGS][mastery] *
                  (pCard->to_enemy_buildings + pCard->to_enemy_buildings2);

    if (pCard->to_enemy_quarry_lvl == 99 || pCard->to_enemy_quarry_lvl2 == 99) {
        element_power = player->quarry_level - enemy->quarry_level;  // 5
    } else {
        element_power =
            -(pCard->to_enemy_quarry_lvl + pCard->to_enemy_quarry_lvl2);  // 5
    }
    card_power += mastery_coeff[E_QUARRY][mastery] * element_power;

    if (pCard->to_enemy_magic_lvl == 99 || pCard->to_enemy_magic_lvl2 == 99) {
        element_power = player->magic_level - enemy->magic_level;  // 40
    } else {
        element_power =
            -(pCard->to_enemy_magic_lvl + pCard->to_enemy_magic_lvl2);
    }
    card_power += mastery_coeff[E_MAGIC][mastery] * element_power;

    if (pCard->to_enemy_zoo_lvl == 99 || pCard->to_enemy_zoo_lvl2 == 99) {
        element_power = player->zoo_level - enemy->zoo_level;  // 40
    } else {
        element_power = -(pCard->to_enemy_zoo_lvl + pCard->to_enemy_zoo_lvl2);
    }
    card_power += mastery_coeff[E_ZOO][mastery] * element_power;

    if (pCard->to_enemy_bricks == 99 || pCard->to_enemy_bricks2 == 99) {
        element_power = player->resource_bricks - enemy->resource_bricks;  // 2
    } else {
        element_power = -(pCard->to_enemy_bricks + pCard->to_enemy_bricks2);
    }
    card_power += mastery_coeff[E_RES][mastery] * element_power;

    if (pCard->to_enemy_gems == 99 || pCard->to_enemy_gems2 == 99) {
        element_power = player->resource_gems - enemy->resource_gems;  // 2
    } else {
        element_power = -(pCard->to_enemy_gems + pCard->to_enemy_gems2);
    }
    card_power += mastery_coeff[E_RES][mastery] * element_power;

    if (pCard->to_enemy_beasts == 99 || pCard->to_enemy_beasts2 == 99) {
        element_power = player->resource_beasts - enemy->resource_beasts;  // 2
    } else {
        element_power = -(pCard->to_enemy_beasts + pCard->to_enemy_beasts2);
    }
    card_power += mastery_coeff[E_RES][mastery] * element_power;

    if (pCard->field_30 || pCard->field_4D)
        card_power *= 10;

    if (pCard->card_resource_type == 1) {
        element_power = player->resource_bricks - pCard->needed_bricks;
    } else if (pCard->card_resource_type == 2) {
        element_power = player->resource_gems - pCard->needed_gems;
    } else if (pCard->card_resource_type == 3) {
        element_power = player->resource_beasts - pCard->needed_beasts;
    }
    if (element_power > 3)
        element_power = 3;
    card_power += 5 * element_power;

    if (enemy->tower_height <= pCard->to_enemy_tower2 + pCard->to_enemy_tower)
        card_power += 9999;

    if (pCard->to_enemy_tower2 + pCard->to_enemy_tower + pCard->to_enemy_wall +
            pCard->to_enemy_wall2 + pCard->to_enemy_buildings +
            pCard->to_enemy_buildings2 >=
        enemy->wall_height + enemy->tower_height) {
        card_power += 9999;
    }

    if ((pCard->to_player_tower2 + pCard->to_pl_enm_tower2 +
         pCard->to_player_tower + pCard->to_pl_enm_tower +
         player->tower_height) >= max_tower_height) {
        card_power += 9999;
    }

    return card_power;
}

bool OpponentsAITurn(int player_num) {
    assert(player_num != 0);

    int ai_player_cards_count = GetPlayerHandCardCount(player_num);
    if (ai_player_cards_count == 0) return true;

    // opponent_mastery = 2; // testing

    opponents_turn = 1;
    if (opponent_mastery == 0) {
        // select card at random to play
        int random_card_slot;
        if (need_to_discard_card == 0) {
            for (int i = 0; i < 10; ++i) {
                random_card_slot = grng->randomInSegment(0, ai_player_cards_count - 1);
                if (CanCardBePlayed(player_num, random_card_slot))
                    return PlayCard(player_num, random_card_slot);
            }
        }

        // if that fails discard card at random
        random_card_slot = grng->randomInSegment(0, ai_player_cards_count - 1);
        return DiscardCard(player_num, random_card_slot);

    } else if ((opponent_mastery == 1) || (opponent_mastery == 2)) {
        // apply some cunning
        ArcomagePlayer *player = &am_Players[player_num];
        ArcomagePlayer *enemy = &am_Players[(player_num + 1) % 2];

        // wipe cards power array - set negative for unfilled card slots
        for (int i = 0; i < 10; ++i) {
            if (i >= ai_player_cards_count) {
                cards_power[i].slot_index = -1;
                cards_power[i].card_power = -9999;
            } else {
                cards_power[i].slot_index = i;
                cards_power[i].card_power = 0;
            }
        }

        // calculate how effective each card would be
        for (int i = 0; i < ai_player_cards_count; ++i) {
            ArcomageCard *calc_card = &pCards[am_Players[player_num].cards_at_hand[cards_power[i].slot_index]];
            cards_power[i].card_power =
                CalculateCardPower(player, enemy, calc_card, opponent_mastery - 1);
        }

        // bubble sort the card powers in order
        for (int j = ai_player_cards_count - 1; j >= 0; --j) {
            for (int m = 0; m < j; ++m) {
                if (cards_power[m].card_power < cards_power[m + 1].card_power) {
                    int tempslot = cards_power[m].slot_index;
                    int temppow = cards_power[m].card_power;
                    cards_power[m].slot_index = cards_power[m + 1].slot_index;
                    cards_power[m].card_power = cards_power[m + 1].card_power;
                    cards_power[m + 1].slot_index = tempslot;
                    cards_power[m + 1].card_power = temppow;
                }
            }
        }

        // if we have to discard pick the least powerful to chuck
        int discard_slot = 0;
        for (int i = ai_player_cards_count - 1; i; --i)
            if (i >= 0 && pCards[am_Players[player_num].cards_at_hand[cards_power[i].slot_index]].can_be_discarded)
                discard_slot = cards_power[i].slot_index;

        if (!need_to_discard_card) {
            // try and play most powerful card
            for (int i = 0; i < ai_player_cards_count - 1; ++i)
                if (CanCardBePlayed(player_num, cards_power[i].slot_index) && cards_power[i].card_power)
                    return PlayCard(player_num, cards_power[i].slot_index);
        }

        // fall back - have to discard
        return DiscardCard(player_num, discard_slot);
    }
    return true;  // result != 0;
}

/**
 * Sets the phase of the next frame of a move from whose turn it is and what moves on the board. The input of a frame
 * acts in the phase the frame starts in.
 */
static void updateMovePhase() {
    if (am_Players[current_player_num].IsHisTurn != 1) {
        pArcomageGame->_phase = ARCOMAGE_OPPONENT_TURN;
    } else if (playdiscard_anim_start || drawn_card_anim_start) {
        pArcomageGame->_phase = ARCOMAGE_ANIMATION;
    } else {
        pArcomageGame->_phase = ARCOMAGE_PLAYER_TURN;
    }
}

/**
 * Starts a move of the current player, which lasts until a card it played or discarded has landed with no action left,
 * or until the game is resigned.
 */
static void beginMove() {
    // reset player turn
    opponents_turn = 0;
    num_actions_left = 0;

    // reset animations
    animation_stage = 20;
    drawn_card_anim_cnt = 10;
    hide_card_anim_count = 5;
    discarded_card_id = -1;
    if (drawn_card_slot_index != -1) drawn_card_anim_start = 1;

    updateMovePhase();
}

/**
 * Starts the current player's turn: the resources grow, a card is drawn and the first move begins.
 */
static void beginTurn() {
    IncreaseResourcesInTurn(current_player_num);
    played_card_id = -1;
    GetNextCardFromDeck(current_player_num);
    beginMove();
}

/**
 * After the frame that ended a move: another move while the hand is over the limit or the card played gave one, the
 * other player's turn, or the end of the game.
 */
static void endMove() {
    bool actionsLeft = num_actions_left > 0;
    if (GetPlayerHandCardCount(current_player_num) <= minimum_cards_at_hand) {
        need_to_discard_card = 0;
    } else {
        need_to_discard_card = 1;
        if (!pArcomageGame->_forceExit) {
            beginMove();
            return;
        }
    }

    if (actionsLeft) {
        played_card_id = -1;
        GetNextCardFromDeck(current_player_num);
        beginMove();
        return;
    }

    pArcomageGame->_gameOver = IsGameOver();
    if (!pArcomageGame->_gameOver) TurnChange();
    if (pArcomageGame->_forceExit) pArcomageGame->_gameOver = 1;
    if (!pArcomageGame->_gameOver) {
        beginTurn();
        return;
    }

    GameResultsApply();

    if (pArcomageGame->_checkExit == 0) {
        // add in pause till keypress here
        pArcomageGame->_phase = ARCOMAGE_GAME_OVER;
        pArcomageGame->_gameOverFrames = 0;
    } else {
        pArcomageGame->_phase = ARCOMAGE_FINISHED;
    }
}

/**
 * A frame of a move. The player's input has acted already, the opponent acts here.
 */
static void moveFrame() {
    if (engine->config->graphics.FPSLimit.value() > 0)
        pArcomageGame->_frameLimiter.tick(pArcomageGame->_targetFPS);

    bool moveOver = pArcomageGame->_forceExit;

    // time to start the AIs turn
    if (am_Players[current_player_num].IsHisTurn != 1 && !opponents_turn &&
        !playdiscard_anim_start && !drawn_card_anim_start) {
        if (hide_card_anim_start) hide_card_anim_runnning = 1;
        OpponentsAITurn(current_player_num);
        playdiscard_anim_start = 1;
    }

    if (drawn_card_slot_index != -1 && drawn_card_anim_cnt > 10) drawn_card_anim_cnt = 10;

    if (pArcomageGame->_phase != ARCOMAGE_PLAYER_TURN) {
        // player cant act
        // card drawing animation
        if (drawn_card_anim_start) {
            --drawn_card_anim_cnt;
            if (drawn_card_anim_cnt < 0) {
                drawn_card_anim_start = 0;
                drawn_card_anim_cnt = 10;
                moveOver = false;
                if (GetPlayerHandCardCount(current_player_num) <= minimum_cards_at_hand)
                    GetNextCardFromDeck(current_player_num);
            }
        }

        // card played/ discarded animation
        if (playdiscard_anim_start) {
            --animation_stage;
            if (animation_stage < 0) {
                if (num_actions_left > 1) {
                    --num_actions_left;
                    opponents_turn = 0;
                } else {
                    moveOver = true;
                }
                playdiscard_anim_start = 0;
                animation_stage = 20;
            }
        }
    }

    // always redraw
    DrawGameUI();

    if (moveOver) {
        endMove();
    } else {
        updateMovePhase();
    }
}

/**
 * A frame of the game over screen, which a click or a key leaves.
 */
static void gameOverFrame() {
    if (engine->config->graphics.FPSLimit.value() > 0)
        pArcomageGame->_frameLimiter.tick(pArcomageGame->_targetFPS);

    Pointi explos_coords;

    pArcomageGame->_gameOverFrames++;
    if (pArcomageGame->_gameOverFrames >= 8) {
        pArcomageGame->_gameOverFrames = 0;
        if (pArcomageGame->_gameWinner == 1) {
            if (am_Players[1].tower_height > 0) {
                int div = (am_Players[1].tower_height / 10);
                if (div == 0) div = 1;
                am_Players[1].tower_height -= div;
                explos_coords.x = 514;
                explos_coords.y = 296;
                new_explosion_effect(&explos_coords, -div);
            }
            if (am_Players[1].wall_height > 0) {
                int div = (am_Players[1].wall_height / 10);
                if (div == 0) div = 1;
                am_Players[1].wall_height -= div;
                explos_coords.x = 442;
                explos_coords.y = 296;
                new_explosion_effect(&explos_coords, -div);
            }
        } else {
            if (am_Players[0].tower_height > 0) {
                int div = (am_Players[0].tower_height / 10);
                if (div == 0) div = 1;
                am_Players[0].tower_height -= div;
                explos_coords.x = 122;
                explos_coords.y = 296;
                new_explosion_effect(&explos_coords, -div);
            }
            if (am_Players[0].wall_height > 0) {
                int div = (am_Players[0].wall_height / 10);
                if (div == 0) div = 1;
                am_Players[0].wall_height -= div;
                explos_coords.x = 180;
                explos_coords.y = 296;
                new_explosion_effect(&explos_coords, -div);
            }
        }
    }

    // draw you lost/ you won + fireworks

    int rand = vrng->randomInSegment(0, 38);
    if (rand == 38) {
        if (pArcomageGame->_gameWinner == 1) {
            explos_coords.x = vrng->randomInSegment(75, 175);
            explos_coords.y = vrng->randomInSegment(50, 150);
            new_explosion_effect(&explos_coords, 5);
        } else {
            explos_coords.x = vrng->randomInSegment(465, 565);
            explos_coords.y = vrng->randomInSegment(50, 150);
            new_explosion_effect(&explos_coords, 5);
        }
    }

    DrawGameUI();
}

/**
 * What the game does after its first frame, which it draws before the sprites are loaded: the setup and the first
 * turn.
 */
static void startGame() {
    // load in layout pic containing all AM sprites and set fonts
    ArcomageGame::LoadSprites();
    pArcomageGame->pfntComic = assets->pFontComic.get();
    pArcomageGame->pfntArrus = assets->pFontArrus.get();

    // calc and clear shown table card slots
    hide_card_anim_runnning = 0;
    hide_card_anim_start = 0;
    for (int i = 0; i < 10; ++i) {
        int xslot = (i + 1) % 4;
        int yslot = (i + 1) / 4;
        shown_cards[i].uCardId = -1;
        shown_cards[i].discarded = 0;
        shown_cards[i].table_pos.x = 100 * xslot + 120;
        shown_cards[i].table_pos.y = 138 * yslot + 18;
        shown_cards[i].hide_anim_spd.x = -100 * xslot / 5;
        shown_cards[i].hide_anim_spd.y = -138 * yslot / 5;
        shown_cards[i].hide_anim_pos.x = shown_cards[i].table_pos.x;
        shown_cards[i].hide_anim_pos.y = shown_cards[i].table_pos.y;
    }

    // create new explosion effect struct array
    for (size_t i = 0; i < am_effects_array.size(); ++i) {
        am_effects_array[i].have_effect = 0;
        am_effects_array[i].explosion_eff = explosion_effect_struct::New();
    }

    // load in start condtions and create initial deck and deal
    SetStartGameData();
    InitalHandsFill();

    // set card params
    current_card_slot_index = -1;
    drawn_card_slot_index = -1;
    need_to_discard_card = 0;
    num_cards_to_discard = 0;
    playdiscard_anim_start = 0;
    mouseControl = true;
    pArcomageGame->_mousePos = Pointi();

    // set exiting params
    pArcomageGame->_forceExit = 0;
    pArcomageGame->_checkExit = 0;
    pArcomageGame->_gameOver = 0;

    // reset timer
    pArcomageGame->_frameLimiter.reset();

    beginTurn();
}

/**
 * Ends the game, back to the tavern.
 */
static void finishGame() {
    for (size_t i = 0; i < am_effects_array.size(); ++i) {
        am_effects_array[i].explosion_eff->Clear(1, 1);
        am_effects_array[i].explosion_eff->Free();
    }

    pArcomageGame->_window.reset();
    assets->evict(std::move(pArcomageGame->pGameBackground));
    assets->evict(std::move(pArcomageGame->pSprites));

    pArcomageGame->_gameInProgress = false;

    if (pMovie_Track) BackToHouseMenu();

    render->Present(); // The game ends in a frame of its own, which draws nothing.
}

void ArcomageGame::runFrame() {
    switch (pArcomageGame->_phase) {
    case ARCOMAGE_LOADING:
        DrawGameUI();
        startGame();
        break;
    case ARCOMAGE_GAME_OVER:
        gameOverFrame();
        break;
    case ARCOMAGE_FINISHED:
        break;
    default:
        moveFrame();
        break;
    }

    pArcomageGame->_inputTaken = false;
    if (pArcomageGame->_phase == ARCOMAGE_FINISHED)
        finishGame();
}

void SetStartGameData() {
    signed int j;                       // edx@7
    int card_id_counter;                // edx@13
    signed int i;                       // ecx@13
    signed int card_dispenser_counter;  // eax@13

    SetStartConditions();

    current_player_num = !Player_Gets_First_Turn;
    am_Players[1].pPlayerName = pArcomageGame->_player2Name;
    am_Players[1].IsHisTurn = 0;  // !Player_Gets_First_Turn;
    am_Players[0].pPlayerName = pArcomageGame->_player1Name;
    am_Players[0].IsHisTurn = 1;  // Player_Gets_First_Turn;

    for (i = 0; i < 2; ++i) {
        am_Players[i].tower_height = start_tower_height;
        am_Players[i].wall_height = start_wall_height;
        am_Players[i].quarry_level = start_quarry_level;
        am_Players[i].magic_level = start_magic_level;
        am_Players[i].zoo_level = start_zoo_level;
        am_Players[i].resource_bricks = start_bricks_amount;
        am_Players[i].resource_gems = start_gems_amount;
        am_Players[i].resource_beasts = start_beasts_amount;

        for (j = 0; j < 10; ++j) {
            am_Players[i].cards_at_hand[j] = -1;
            if (Player_Cards_Shift) {
                am_Players[i].card_shift[j].x = -1;
                am_Players[i].card_shift[j].y = -1;
            } else {
                am_Players[i].card_shift[j].x = 0;
                am_Players[i].card_shift[j].y = 0;
            }
        }
    }
    deckMaster.name = "Master Deck";
    for (i = 0, card_dispenser_counter = -2, card_id_counter = 0; i < DECK_SIZE;
         ++i, ++card_dispenser_counter) {
        deckMaster.cardsInUse[i] = 0;
        deckMaster.cards_IDs[i] = card_id_counter;
        switch (card_dispenser_counter) {
            case 0:
            case 2:
            case 6:
            case 9:
            case 13:
            case 18:
            case 23:
            case 33:
            case 36:
            case 38:
            case 44:
            case 46:
            case 52:
            case 57:
            case 69:
            case 71:
            case 75:
            case 79:
            case 81:
            case 84:
            case 89:
                break;
            default:
                ++card_id_counter;
        }
    }
    FillPlayerDeck();
}

void FillPlayerDeck() {
    int m;
    int rand_deck_pos = 0;
    char card_taken_flags[DECK_SIZE];
    int i, j;

    ArcomageGame::playSound(20);
    memset(deckMaster.cardsInUse, 0, DECK_SIZE);
    memset(card_taken_flags, 0, DECK_SIZE);

    for (i = 0; i < 2; ++i) {
        for (j = 0; j < 10; ++j) {
            if (am_Players[i].cards_at_hand[j] > -1) {
                for (m = 0; m < DECK_SIZE; ++m) {
                    if (deckMaster.cards_IDs[m] ==
                            am_Players[i].cards_at_hand[j] &&
                        deckMaster.cardsInUse[m] == 0) {
                        // mark which cards are already in players hands
                        deckMaster.cardsInUse[m] = 1;
                        break;
                    }
                }
            }
        }
    }

    for (i = 0; i < DECK_SIZE; ++i) {
        do {
            rand_deck_pos = grng->random(DECK_SIZE);
        } while (card_taken_flags[rand_deck_pos] == 1);

        card_taken_flags[rand_deck_pos] = 1;
        playDeck.cards_IDs[i] = deckMaster.cards_IDs[rand_deck_pos];
        playDeck.cardsInUse[i] = deckMaster.cardsInUse[rand_deck_pos];
    }

    deck_walk_index = 0;
}

void InitalHandsFill() {
    for (int i = 0; i < minimum_cards_at_hand; ++i)
        GetNextCardFromDeck(Player_Gets_First_Turn);
}

void GetNextCardFromDeck(int player_num) {
    signed int deck_index;      // eax@1
    int new_card_id;            // edi@1
    signed int card_slot_indx;  // eax@7

    deck_index = deck_walk_index;
    for (;;) {
        if (deck_index >= DECK_SIZE) {
            FillPlayerDeck();
            deck_index = deck_walk_index = 0;
        }
        if (!playDeck.cardsInUse[deck_index]) {
            new_card_id = playDeck.cards_IDs[deck_index];
            ++deck_index;
            deck_walk_index = deck_index;
            break;
        }
        ++deck_index;
        deck_walk_index = deck_index;
    }

    ArcomageGame::playSound(21);
    card_slot_indx = GetEmptyCardSlotIndex(player_num);
    if (card_slot_indx != -1) {
        drawn_card_slot_index = card_slot_indx;
        am_Players[player_num].cards_at_hand[card_slot_indx] = new_card_id;
        // Note that we're using grng here for a reason - we want recorded mouse clicks to work.
        am_Players[player_num].card_shift[card_slot_indx].x = grng->randomInSegment(-4, 4);
        am_Players[player_num].card_shift[card_slot_indx].y = grng->randomInSegment(-4, 4);
        drawn_card_anim_start = 1;
    }
}

int GetEmptyCardSlotIndex(int player_num) {
    // find first empty card slot
    for (int i = 0; i < 10; ++i)
        if (am_Players[player_num].cards_at_hand[i] == -1)
            return i;
    return -1;
}

void IncreaseResourcesInTurn(int player_num) {
    // increase player resources
    am_Players[player_num].resource_bricks +=
        quarry_bonus + am_Players[player_num].quarry_level;
    am_Players[player_num].resource_gems +=
        magic_bonus + am_Players[player_num].magic_level;
    am_Players[player_num].resource_beasts +=
        zoo_bonus + am_Players[player_num].zoo_level;
}

void TurnChange() {
    if (!pArcomageGame->_forceExit) {
        if (am_Players[0].IsHisTurn != 1 || am_Players[1].IsHisTurn != 1) {
            ++current_player_num;
            hide_card_anim_start = 1;
            if (current_player_num >= 2) current_player_num = 0;
        } else {
            // this is never called - pause when switching turns
            assert(false);
        }
    }
}

bool IsGameOver() {
    // check if victory conditions have been met
    bool result = false;
    for (int i = 0; i < 2; ++i) {
        if (am_Players[i].tower_height <= 0) result = true;
        if (am_Players[i].tower_height >= max_tower_height) result = true;
        if (am_Players[i].resource_bricks >= max_resources_amount ||
            am_Players[i].resource_gems >= max_resources_amount ||
            am_Players[i].resource_beasts >= max_resources_amount)
            result = true;
    }

    return result;
}

void DrawGameUI() {
    updateUiPresentation();
    render->ClearTarget(); // Black around the board.
    render->BeginScene2D();
    pArcomageGame->_window->gui()->paint();
    render->Present();
}

ArcomageBoard::ArcomageBoard() {
    setMouseTracking(true);
}

void ArcomageBoard::paint() {
    ScopedUiTranslation translation(boardOrigin());

    // draw background
    render->DrawQuad2D(pArcomageGame->pGameBackground, {0, 0});
    if (!pArcomageGame->pSprites)
        return; // The first frame of a game is drawn before its sprites are loaded.

    // draw gui items
    DrawRectanglesForText();
    DrawCards();
    DrawPlayersTowers();
    DrawPlayersWall();
    DrawPlayersText();

    DrawCardAnimation(animation_stage);

    if (current_player_num == 0)
        current_card_slot_index = DrawCardsRectangles(current_player_num);

    // update explosion effects
    for (size_t i = 0; i < am_effects_array.size(); ++i)
        if (am_effects_array[i].have_effect)
            am_effects_array[i].explosion_eff->UpdateEffect();
    DrawSparks();

    // draw texts
    if (pArcomageGame->_checkExit) {
        std::string t = "Are you sure you want to resign?\n    Press ESC again to confirm";
        Pointi p(200, 200);
        am_DrawText(t, &p);
    }
    if (pArcomageGame->_gameOver) {
        std::string t = "Game Over!";
        Pointi p(270, 200);
        am_DrawText(t, &p);
    }
}

void ArcomageBoard::click(PlatformMouseButton button) {
    mouseControl = true;
    // only accept one input a frame
    if (pArcomageGame->_inputTaken)
        return;
    pArcomageGame->_checkExit = 0;
    if (button == BUTTON_RIGHT) {
        discardLitCard();
    } else {
        playLitCard();
    }
}

bool ArcomageBoard::mousePressEvent(const WidgetMouseEvent &event) {
    _pressedButtons = event.buttons;
    defer([button = event.button] { click(button); }, DEFERRED_CALL_INPUT);
    return true;
}

void ArcomageBoard::mouseReleaseEvent(const WidgetMouseEvent &event) {
    _pressedButtons = event.buttons;
    defer([] { mouseControl = true; }, DEFERRED_CALL_INPUT);
}

void ArcomageBoard::mouseMoveEvent(const WidgetMouseEvent &event) {
    PlatformMouseButtons held = event.buttons & _pressedButtons; // A move clicks again with what's held since a press on the board.
    defer([position = event.position - boardOrigin(), held] {
        mouseControl = true;
        pArcomageGame->_mousePos = position;
        if (held & BUTTON_LEFT)
            click(BUTTON_LEFT);
        if (held & BUTTON_RIGHT)
            click(BUTTON_RIGHT); // With both held the play wins, the game takes one input a frame.
    }, DEFERRED_CALL_INPUT);
}

bool ArcomageBoard::keyPressEvent(const WidgetKeyEvent &event) {
    if (event.isAutoRepeat)
        return false;
    std::initializer_list<InputAction> actions = {INPUT_ACTION_ESCAPE, INPUT_ACTION_ARCOMAGE_PLAY_CARD, INPUT_ACTION_ARCOMAGE_DISCARD,
                                                  INPUT_ACTION_ARCOMAGE_LEFT, INPUT_ACTION_ARCOMAGE_RIGHT};
    bool boardKey = std::ranges::any_of(actions, [&](InputAction action) { return event.matches(action); });
    if (!boardKey && !pArcomageGame->_checkExit)
        return false;
    defer([event] { pressKey(event); }, DEFERRED_CALL_INPUT);
    return true;
}

void ArcomageBoard::pressKey(const WidgetKeyEvent &event) {
    // only accept one input a frame
    if (pArcomageGame->_inputTaken)
        return;

    if (event.matches(INPUT_ACTION_ESCAPE)) {
        escapeGame();
    } else if (pArcomageGame->_checkExit == 1) {
        pArcomageGame->_checkExit = 0; // absorb the keypress and reset the check status
    } else if (event.matches(INPUT_ACTION_ARCOMAGE_PLAY_CARD)) {
        mouseControl = false;
        playLitCard();
    } else if (event.matches(INPUT_ACTION_ARCOMAGE_DISCARD)) {
        mouseControl = false;
        discardLitCard();
    } else if (event.matches(INPUT_ACTION_ARCOMAGE_LEFT)) {
        mouseControl = false;
        selectCardToLeft();
    } else if (event.matches(INPUT_ACTION_ARCOMAGE_RIGHT)) {
        mouseControl = false;
        selectCardToRight();
    }
}

Pointi ArcomageBoard::boardOrigin() const {
    Recti area = rect();
    int x = std::max(0, (area.w - LEGACY_UI_SIZE.w) / 2); // An odd unit of margin goes after the board, as an odd pixel does in the vanilla layout.
    int y = std::max(0, (area.h - LEGACY_UI_SIZE.h) / 2);
    return area.topLeft() + Pointi(x, y);
}

ArcomageGui::ArcomageGui(WidgetWindow *window) {
    addWindow(window);
    root().addChild(&_board.box(), 0, 0);
    addWidget(&_board, window);
    _board.setFocus();
}

GUIWindow_Arcomage::GUIWindow_Arcomage() : GUIWindow(WINDOW_ARCOMAGE, {0, 0}, render->GetRenderDimensions()) {}

GUIWindow_Arcomage::~GUIWindow_Arcomage() = default;

void DrawRectanglesForText() {
    Recti pSrcRect;
    Pointi pTargetXY;

    // resources rectangles
    pSrcRect.x = 765;
    pSrcRect.y = 0;
    pSrcRect.w = 843 - pSrcRect.x;
    pSrcRect.h = 216 - pSrcRect.y;

    pTargetXY.x = 8;
    pTargetXY.y = 56;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetXY);

    pTargetXY.x = 555;
    pTargetXY.y = 56;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetXY);

    // players name rectangle
    pSrcRect.x = 283;
    pSrcRect.y = 166;
    pSrcRect.w = 361 - pSrcRect.x;
    pSrcRect.h = 190 - pSrcRect.y;
    pTargetXY.x = 8;
    pTargetXY.y = 13;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetXY);

    pTargetXY.x = 555;
    pTargetXY.y = 13;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetXY);

    // tower height rectangle
    pSrcRect.x = 234;
    pSrcRect.y = 166;
    pSrcRect.w = 283 - pSrcRect.x;
    pSrcRect.h = 190 - pSrcRect.y;
    pTargetXY.x = 100;
    pTargetXY.y = 296;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetXY);

    pTargetXY.x = 492;
    pTargetXY.y = 296;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetXY);

    // wall height rectangle
    pSrcRect.x = 192;
    pSrcRect.y = 166;
    pSrcRect.w = 234 - pSrcRect.x;
    pSrcRect.h = 190 - pSrcRect.y;
    pTargetXY.x = 168;
    pTargetXY.y = 296;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetXY);

    pTargetXY.x = 430;
    pTargetXY.y = 296;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetXY);
}

void DrawPlayersText() {
    int res_value;
    std::string text_buff;
    Pointi text_position;

    if (need_to_discard_card) {
        text_buff = localization->str(LSTR_DISCARD_A_CARD);
        text_position.x = 320 - pArcomageGame->pfntComic->GetLineWidth(text_buff) / 2;
        text_position.y = 306;
        am_DrawText(text_buff, &text_position);
    }

    // player names
    text_buff = am_Players[0].pPlayerName;
    if (current_player_num == 0) text_buff += "***";
    text_position.x = 47 - pArcomageGame->pfntComic->GetLineWidth(text_buff) / 2;
    text_position.y = 21;
    am_DrawText(text_buff, &text_position);

    text_buff = am_Players[1].pPlayerName;
    if (current_player_num == 1) text_buff += "***";
    text_position.x = 595 - pArcomageGame->pfntComic->GetLineWidth(text_buff) / 2;
    text_position.y = 21;
    am_DrawText(text_buff, &text_position);

    // tower heights
    text_buff = toString(am_Players[0].tower_height);
    text_position.x = 123 - pArcomageGame->pfntComic->GetLineWidth(text_buff) / 2;
    text_position.y = 305;
    am_DrawText(text_buff, &text_position);

    text_buff = toString(am_Players[1].tower_height);
    text_position.x = 515 - pArcomageGame->pfntComic->GetLineWidth(text_buff) / 2;
    text_position.y = 305;
    am_DrawText(text_buff, &text_position);

    // wall heights
    text_buff = toString(am_Players[0].wall_height);
    text_position.x = 188 - pArcomageGame->pfntComic->GetLineWidth(text_buff) / 2;
    text_position.y = 305;
    am_DrawText(text_buff, &text_position);

    text_buff = toString(am_Players[1].wall_height);
    text_position.x = 451 - pArcomageGame->pfntComic->GetLineWidth(text_buff) / 2;
    text_position.y = 305;
    am_DrawText(text_buff, &text_position);

    // quarry levels
    res_value = am_Players[0].quarry_level;
    if (use_start_bonus) res_value = am_Players[0].quarry_level + quarry_bonus;
    text_position.x = 14;
    text_position.y = 92;
    DrawPlayerLevels(toString(res_value), &text_position);

    res_value = am_Players[1].quarry_level;
    if (use_start_bonus) res_value = am_Players[1].quarry_level + quarry_bonus;
    text_position.y = 92;
    text_position.x = 561;
    DrawPlayerLevels(toString(res_value), &text_position);

    // magic levels
    res_value = am_Players[0].magic_level;
    if (use_start_bonus) res_value = am_Players[0].magic_level + magic_bonus;
    text_position.y = 164;
    text_position.x = 14;
    DrawPlayerLevels(toString(res_value), &text_position);

    res_value = am_Players[1].magic_level;
    if (use_start_bonus) res_value = am_Players[1].magic_level + magic_bonus;
    text_position.y = 164;
    text_position.x = 561;
    DrawPlayerLevels(toString(res_value), &text_position);

    // zoo levels
    res_value = am_Players[0].zoo_level;
    if (use_start_bonus) res_value = am_Players[0].zoo_level + zoo_bonus;
    text_position.y = 236;
    text_position.x = 14;
    DrawPlayerLevels(toString(res_value), &text_position);

    res_value = am_Players[1].zoo_level;
    if (use_start_bonus) res_value = am_Players[1].zoo_level + zoo_bonus;
    text_position.y = 236;
    text_position.x = 561;
    DrawPlayerLevels(toString(res_value), &text_position);

    // bricks
    text_position.y = 114;
    text_position.x = 10;
    DrawBricksCount(toString(am_Players[0].resource_bricks), &text_position);

    text_position.x = 557;
    text_position.y = 114;
    DrawBricksCount(toString(am_Players[1].resource_bricks), &text_position);

    // gems
    text_position.x = 10;
    text_position.y = 186;
    DrawGemsCount(toString(am_Players[0].resource_gems), &text_position);

    text_position.x = 557;
    text_position.y = 186;
    DrawGemsCount(toString(am_Players[1].resource_gems), &text_position);

    // beasts
    text_position.x = 10;
    text_position.y = 258;
    DrawBeastsCount(toString(am_Players[0].resource_beasts), &text_position);

    text_position.x = 557;
    text_position.y = 258;
    DrawBeastsCount(toString(am_Players[1].resource_beasts), &text_position);
}

void DrawPlayerLevels(std::string_view str, Pointi *pXY) {
    Recti pSrcRect;
    Pointi pTargetPoint;

    pTargetPoint.x = pXY->x;
    pTargetPoint.y = pXY->y;
    for (char i : str) {
        // get each digit
        if (i) {
            // calc position in sprite layout
            int v7 = 22 * i;
            pSrcRect.x = v7 - 864;
            pSrcRect.y = 190;
            pSrcRect.w = v7 - 842 - pSrcRect.x;
            pSrcRect.h = 207 - pSrcRect.y;
            // draw digit
            // TODO(captainurist): this was drawn with blendMode = 1 in original binary, did it have special meaning?
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetPoint);
            pTargetPoint.x += 22;
        }
    }
}

void DrawBricksCount(std::string_view str, Pointi *pXY) {
    Recti pSrcRect;
    Pointi pTargetPoint;

    pTargetPoint.x = pXY->x;
    pTargetPoint.y = pXY->y;
    for (char i : str) {
        // get each digit
        if (i) {
            // calc position in sprite layout
            int v7 = 13 * i;
            pSrcRect.x = v7 - 370;
            pSrcRect.y = 128;
            pSrcRect.w = v7 - 357 - pSrcRect.x;
            pSrcRect.h = 138 - pSrcRect.y;
            // draw digit
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetPoint);
            pTargetPoint.x += 13;
        }
    }
}

void DrawGemsCount(std::string_view str, Pointi *pXY) {
    Recti pSrcRect;
    Pointi pTargetPoint;

    pTargetPoint.x = pXY->x;
    pTargetPoint.y = pXY->y;
    for (char i : str) {
        // get each digit
        if (i) {
            // calc position in sprite layout
            int  v7 = 13 * i;
            pSrcRect.x = v7 - 370;
            pSrcRect.y = 138;
            pSrcRect.w = v7 - 357 - pSrcRect.x;
            pSrcRect.h = 148 - pSrcRect.y;
            // draw digit
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetPoint);
            pTargetPoint.x += 13;
        }
    }
}

void DrawBeastsCount(std::string_view str, Pointi *pXY) {
    Recti pSrcRect;
    Pointi pTargetPoint;

    pTargetPoint.x = pXY->x;
    pTargetPoint.y = pXY->y;
    for (char i : str) {
        // get each digit
        if (i) {
            // calc position in sprite layout
            int x_offset = 13 * i;
            pSrcRect.x = x_offset - 370;
            pSrcRect.y = 148;
            pSrcRect.w = x_offset - 357 - pSrcRect.x;
            pSrcRect.h = 158 - pSrcRect.y;
            // draw digit
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcRect, pTargetPoint);
            pTargetPoint.x += 13;
        }
    }
}

void DrawPlayersTowers() {
    Recti pSrcXYZW;
    Pointi pTargetXY;

    // draw player 0 tower
    int tower_height = am_Players[0].tower_height;
    // check limits
    if (tower_height > max_tower_height) tower_height = max_tower_height;
    pSrcXYZW.y = 0;
    pSrcXYZW.x = 892;
    pSrcXYZW.w = 937 - pSrcXYZW.x;
    // calc height ratio
    int tower_top = 200 * tower_height / max_tower_height;
    pSrcXYZW.h = tower_top - pSrcXYZW.y;
    pTargetXY.x = 102;
    pTargetXY.y = 297 - tower_top;
    if (tower_height > 0) render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);  // tower body

    // draw player 0 top
    pSrcXYZW.y = 0;
    pSrcXYZW.x = 384;
    pSrcXYZW.w = 452 - pSrcXYZW.x;
    pSrcXYZW.h = 94 - pSrcXYZW.y;
    pTargetXY.y = 203 - tower_top;
    pTargetXY.x = 91;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);  // tower top

    // draw player 1 tower
    tower_height = am_Players[1].tower_height;
    // set limits
    if (tower_height > max_tower_height) tower_height = max_tower_height;
    // calc tower height ratio
    tower_top = 200 * tower_height / max_tower_height;
    pSrcXYZW.y = 0;
    pSrcXYZW.x = 892;
    pSrcXYZW.w = 937 - pSrcXYZW.x;
    pSrcXYZW.h = tower_top - pSrcXYZW.y;
    pTargetXY.x = 494;
    pTargetXY.y = 297 - tower_top;
    if (tower_height > 0) render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);

    // draw tower 1 top
    pSrcXYZW.x = 384;
    pSrcXYZW.y = 94;
    pSrcXYZW.w = 452 - pSrcXYZW.x;
    pSrcXYZW.h = 188 - pSrcXYZW.y;
    pTargetXY.x = 483;
    pTargetXY.y = 203 - tower_top;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);
}

void DrawPlayersWall() {
    Recti pSrcXYZW;
    Pointi pTargetXY;

    // draw player 0 wall
    int player_0_h = am_Players[0].wall_height;
    // fix limit
    if (player_0_h > 100) player_0_h = 100;

    // is there any wall the draw
    if (player_0_h > 0) {
        pSrcXYZW.y = 0;
        pSrcXYZW.x = 843;
        // calc ratio of wall to draw
        int player_0_pixh = 200 * player_0_h / 100;
        pSrcXYZW.w = 867 - pSrcXYZW.x;
        pSrcXYZW.h = player_0_pixh - pSrcXYZW.y;
        pTargetXY.x = 177;
        pTargetXY.y = 297 - player_0_pixh;
        render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);
    }

    // draw player 1 wall
    int player_1_h = am_Players[1].wall_height;
    if (player_1_h > 100) player_1_h = 100;
    if (player_1_h > 0) {
        pSrcXYZW.y = 0;
        pSrcXYZW.x = 843;
        int player_1_pixh = 200 * player_1_h / 100;
        pSrcXYZW.w = 867 - pSrcXYZW.x;
        pSrcXYZW.h = player_1_pixh - pSrcXYZW.y;
        pTargetXY.x = 439;
        pTargetXY.y = 297 - player_1_pixh;
        render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);
    }
}

void DrawCards() {
    // draw hand of current player and any cards on the table
    Recti pSrcXYZW;
    Pointi pTargetXY;

    // draw player hand
    int card_count = GetPlayerHandCardCount(current_player_num);
    pTargetXY.y = 327;
    int card_spacing = (LEGACY_UI_SIZE.w - 96 * card_count) / (card_count + 1);
    pTargetXY.x = card_spacing;

    for (int card_slot = 0; card_slot < card_count; ++card_slot) {
        // shift card pos
        if (Player_Cards_Shift) {
            pTargetXY.x += am_Players[current_player_num].card_shift[card_slot].x;
            pTargetXY.y += am_Players[current_player_num].card_shift[card_slot].y;
        }

        if (am_Players[current_player_num].cards_at_hand[card_slot] == -1) {
            // need to acess another slot if card sent for animatoin
            ++card_count;
        } else if (card_slot != drawn_card_slot_index) {
            // draw back of card for opponents turn
            if (am_Players[current_player_num].IsHisTurn == 0 && See_Opponents_Cards == 0) {
                pSrcXYZW.x = 192;
                pSrcXYZW.y = 0;
                pSrcXYZW.w = 288 - pSrcXYZW.x;
                pSrcXYZW.h = 128 - pSrcXYZW.y;
                render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);  // backs of the opponent's cards
            } else {
                pArcomageGame->GetCardRect(am_Players[current_player_num].cards_at_hand[card_slot], &pSrcXYZW);
                if (!CanCardBePlayed(current_player_num, card_slot)) {
                    // inactive cards are drawn greyed out
                    render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY, colorTable.Gray);
                } else {
                    render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);  // active cards
                }
            }
        }

        // unshift by card pos
        if (Player_Cards_Shift) {
            pTargetXY.x -= am_Players[current_player_num].card_shift[card_slot].x;
            pTargetXY.y -= am_Players[current_player_num].card_shift[card_slot].y;
        }

        // shift draw postion along
        pTargetXY.x += card_spacing + 96;
    }

    //  draw shown cards on table
    for (int table_cards = 0; table_cards < 10; ++table_cards) {
        if (hide_card_anim_runnning == 0) {
            // cards stationary
            if (shown_cards[table_cards].uCardId != -1) {
                // draw card - greyed out
                pArcomageGame->GetCardRect(shown_cards[table_cards].uCardId, &pSrcXYZW);
                render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, shown_cards[table_cards].hide_anim_pos, colorTable.Gray);
            }
            if (shown_cards[table_cards].discarded != 0) {
                // draw discarded text
                pTargetXY.x = shown_cards[table_cards].hide_anim_pos.x + 12;
                pTargetXY.y = shown_cards[table_cards].hide_anim_pos.y + 40;
                pSrcXYZW.x = 843;
                pSrcXYZW.y = 200;
                pSrcXYZW.w = 916 - pSrcXYZW.x;
                pSrcXYZW.h = 216 - pSrcXYZW.y;
                render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);
            }
        } else if (hide_card_anim_count <= 0) {
            // animation finished
            if (table_cards == 9) {
                // reset anim at last card
                hide_card_anim_runnning = 0;
                hide_card_anim_start = 0;
                hide_card_anim_count = 5;
            }

            // reset table slot
            shown_cards[table_cards].uCardId = -1;
            shown_cards[table_cards].hide_anim_pos.x = shown_cards[table_cards].table_pos.x;
            shown_cards[table_cards].hide_anim_pos.y = shown_cards[table_cards].table_pos.y;
            shown_cards[table_cards].discarded = 0;
        } else {
            // animation
            if (shown_cards[table_cards].uCardId != -1) {
                // update position and draw
                shown_cards[table_cards].hide_anim_pos.x += shown_cards[table_cards].hide_anim_spd.x;
                shown_cards[table_cards].hide_anim_pos.y += shown_cards[table_cards].hide_anim_spd.y;
                pArcomageGame->GetCardRect(shown_cards[table_cards].uCardId, &pSrcXYZW);
                render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, shown_cards[table_cards].hide_anim_pos, colorTable.Gray);
            }
        }
    }

    // update hide card anim
    if (hide_card_anim_runnning != 0) --hide_card_anim_count;

    // blank deck card
    pSrcXYZW.x = 192;
    pSrcXYZW.y = 0;
    pSrcXYZW.w = 288 - pSrcXYZW.x;
    pSrcXYZW.h = 128 - pSrcXYZW.y;
    pTargetXY.x = 120;
    pTargetXY.y = 18;
    render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY, colorTable.Gray);
}

void DrawCardAnimation(int animation_stage) {
    // draws any card currently in animation stage
    // draw - discard - play

    Recti pSrcXYZW;
    Pointi pTargetXY;

    // drawing card anim
    if (drawn_card_slot_index != -1) {
        if (drawn_card_anim_cnt >= 9) {
            // animation start so calcualte posiotn and speeds
            anim_card_pos_drawncard.y = 18;
            anim_card_pos_drawncard.x = 120;
            int card_count = GetPlayerHandCardCount(current_player_num);
            int card_spacing = (LEGACY_UI_SIZE.w - (96 * card_count)) / (card_count + 1);

            int targetx = drawn_card_slot_index * (card_spacing + 96) + card_spacing;
            int targety = 327;

            if (Player_Cards_Shift) {
                targetx += am_Players[current_player_num].card_shift[drawn_card_slot_index].x;
                targety += am_Players[current_player_num].card_shift[drawn_card_slot_index].y;
            }

            anim_card_spd_drawncard.x = (targetx - (signed)anim_card_pos_drawncard.x) / 10;
            anim_card_spd_drawncard.y = (targety - (signed)anim_card_pos_drawncard.y) / 10;

            // move the card
            anim_card_pos_drawncard.y += anim_card_spd_drawncard.y;
            anim_card_pos_drawncard.x += anim_card_spd_drawncard.x;

            // draw the blank card at animation position
            pSrcXYZW.x = 192;
            pSrcXYZW.y = 0;
            pSrcXYZW.w = 288 - pSrcXYZW.x;
            pSrcXYZW.h = 128 - pSrcXYZW.y;
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, anim_card_pos_drawncard);
        } else {
            // animation is running - update position and draw
            pSrcXYZW.x = 192;
            pSrcXYZW.y = 0;
            pSrcXYZW.w = 288 - pSrcXYZW.x;
            pSrcXYZW.h = 128 - pSrcXYZW.y;
            anim_card_pos_drawncard.x += anim_card_spd_drawncard.x;
            anim_card_pos_drawncard.y += anim_card_spd_drawncard.y;
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, anim_card_pos_drawncard);

            // reset if animation is finished
            if (!drawn_card_anim_cnt) drawn_card_slot_index = -1;
        }
    }
    // end drawing card from deck anim

    // discard card anim
    if (discarded_card_id != -1) {
        // anim runs 20 -> 10
        if (animation_stage <= 10) {
            if (animation_stage == 10) {
                // card has reached its destination - find first table slot
                int card_slot = 0;
                for (card_slot = 0; card_slot < 10; ++card_slot) {
                    if (shown_cards[card_slot].uCardId == -1) {
                        // set card to slot
                        shown_cards[card_slot].uCardId = discarded_card_id;
                        shown_cards[card_slot].discarded = 1;
                        break;
                    }
                }

                // update positiona and draw
                pArcomageGame->GetCardRect(discarded_card_id, &pSrcXYZW);
                pTargetXY.x = shown_cards[card_slot].table_pos.x;
                pTargetXY.y = shown_cards[card_slot].table_pos.y;
                render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY, colorTable.Gray);

                // reset discard anim
                discarded_card_id = -1;
            }
        } else {
            // update pos and draw
            pArcomageGame->GetCardRect(discarded_card_id, &pSrcXYZW);
            anim_card_pos_playdiscard.x += anim_card_spd_playdiscard.x;
            anim_card_pos_playdiscard.y += anim_card_spd_playdiscard.y;
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, anim_card_pos_playdiscard, colorTable.Gray);
        }
    }
    // end discard card anim

    // play card anim
    if (played_card_id != -1) {
        // 20 -> 16 move to play position
        if (animation_stage > 15.0) {
            // update positiona and draw
            pArcomageGame->GetCardRect(played_card_id, &pSrcXYZW);
            anim_card_pos_playdiscard.x += anim_card_spd_playdiscard.x;
            anim_card_pos_playdiscard.y += anim_card_spd_playdiscard.y;
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, anim_card_pos_playdiscard);
            return;
        }

        // 15 -> 6 hold and play card
        if (animation_stage > 5) {
            if (animation_stage == 15) // Card arrived at center, execute effects.
                ApplyCardToPlayer(current_player_num, played_card_id);

            // draw in centre
            pArcomageGame->GetCardRect(played_card_id, &pSrcXYZW);
            pTargetXY.x = 272;
            pTargetXY.y = 173;
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);
            return;
        }

        // 5 set up move to table positon
        if (animation_stage == 5.0) {
            // find slots and update speeds
            anim_card_pos_playdiscard.x = 272;
            anim_card_pos_playdiscard.y = 173;
            int v17;
            for (v17 = 0; v17 < 10; ++v17)
                if (shown_cards[v17].uCardId == -1)
                    break;
            anim_card_spd_playdiscard.x = ((int)shown_cards[v17].table_pos.x - 272) / 5;
            anim_card_spd_playdiscard.y = ((int)shown_cards[v17].table_pos.y - 173) / 5;

            // draw card in position
            pArcomageGame->GetCardRect(played_card_id, &pSrcXYZW);
            pTargetXY.x = 272;
            pTargetXY.y = 173;
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY);
            return;
        }

        // 4-> 1  move to table slot
        if (animation_stage > 0) {
            // update position and draw
            pArcomageGame->GetCardRect(played_card_id, &pSrcXYZW);
            anim_card_pos_playdiscard.x += anim_card_spd_playdiscard.x;
            anim_card_pos_playdiscard.y += anim_card_spd_playdiscard.y;
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, anim_card_pos_playdiscard, colorTable.Gray);
            return;
        }

        // 0 draw in table pos and reset
        if (animation_stage == 0) {
            // find free table slot
            int v19;
            for (v19 = 0; v19 < 10; ++v19) {
                if (shown_cards[v19].uCardId == -1) {
                    shown_cards[v19].uCardId = played_card_id;
                    break;
                }
            }

            // update position and draw
            pArcomageGame->GetCardRect(played_card_id, &pSrcXYZW);
            pTargetXY.x = shown_cards[v19].table_pos.x;
            pTargetXY.y = shown_cards[v19].table_pos.y;
            render->DrawQuad2D(pArcomageGame->pSprites, pSrcXYZW, pTargetXY, colorTable.Gray);

            // reset anim
            played_card_id = -1;
        }
    }
    // end play card anim
}

void ArcomageGame::GetCardRect(int uCardID, Recti *pCardRect) {
    // get card image position from layout
    // slot encoded as 'YX' eg 76 = yslot 7 and xslot 6
    int xslot = pCards[uCardID].slot % 10;
    int yslot = pCards[uCardID].slot / 10;
    pCardRect->y = 128 * yslot + 220;
    pCardRect->x = 96 * xslot;
    pCardRect->h = 128;
    pCardRect->w = 96;
}

int GetPlayerHandCardCount(int player_num) {
    int card_count = 0;
    for (int i = 0; i < 10; ++i)
        if (am_Players[player_num].cards_at_hand[i] != -1)
            ++card_count;

    return card_count;
}

signed int DrawCardsRectangles(int player_num) {
    // draws the framing rectangle around cards on hover
    Recti pRect;
    Color color;

    // only do for the human player
    if (am_Players[player_num].IsHisTurn) {
        // calc spacings and first card position
        int card_count = GetPlayerHandCardCount(player_num);
        int card_spacing = (LEGACY_UI_SIZE.w - 96 * card_count) / (card_count + 1);
        pRect.y = 327;
        pRect.h = 455 - pRect.y;
        pRect.x = card_spacing;
        int card_offset = pRect.x + 96;
        pRect.w = card_offset - pRect.x;

        // loop through hand of cards
        for (int hand_index = 0; hand_index < card_count; hand_index++) {
            // if there is a card
            if (am_Players[player_num].cards_at_hand[hand_index] != -1) {
                // shift rectangle co ords
                if (Player_Cards_Shift) {
                    pRect.x += am_Players[player_num].card_shift[hand_index].x;
                    pRect.y += am_Players[player_num].card_shift[hand_index].y;
                }

                // see if mouse is hovering
                if (mouseControl && pRect.contains(pArcomageGame->_mousePos) || mouseControl == false && current_card_slot_index == hand_index) {
                    if (CanCardBePlayed(player_num, hand_index)) {
                        color = colorTable.White;
                    } else {
                        color = colorTable.Red;
                    }

                    // draw outline and return
                    DrawRect(&pRect, color, 0);
                    return hand_index;
                }

                DrawRect(&pRect, colorTable.Black, 0);

                // unshift rectangle co ords
                if (Player_Cards_Shift) {
                    pRect.x -= am_Players[player_num].card_shift[hand_index].x;
                    pRect.y -= am_Players[player_num].card_shift[hand_index].y;
                }

                // shift offsets along a card width
                pRect.x += card_offset;
            }
        }
    }

    if (mouseControl == false) return std::max(current_card_slot_index - 1, 0);
    // no card hovered
    return -1;
}

bool DiscardCard(int player_num, int card_slot_index) {
    // check for valid card slot
    if (card_slot_index <= -1) return false;

    // can the card be discarded
    if (pCards[am_Players[player_num].cards_at_hand[card_slot_index]].can_be_discarded) {
        // calc animation position and move speed
        int card_count = GetPlayerHandCardCount(current_player_num);
        int card_spacing = (LEGACY_UI_SIZE.w - (96 * card_count)) / (card_count + 1);

        anim_card_pos_playdiscard.x = am_Players[player_num].card_shift[card_slot_index].x + (card_slot_index * (card_spacing + 96) + card_spacing);
        anim_card_pos_playdiscard.y = am_Players[player_num].card_shift[card_slot_index].y + 327;

        // find first free table slot
        int table_slot = 0;
        if (!hide_card_anim_start) {
            for (table_slot = 0; table_slot < 10; ++table_slot)
                if (shown_cards[table_slot].uCardId == -1)
                    break;
        }

        anim_card_spd_playdiscard.x = ((int)shown_cards[table_slot].table_pos.x - (int)anim_card_pos_playdiscard.x) / 10;
        anim_card_spd_playdiscard.y = ((int)shown_cards[table_slot].table_pos.y - (int)anim_card_pos_playdiscard.y) / 10;

        // play sound - set anim card and remove from player
        ArcomageGame::playSound(22);
        discarded_card_id = am_Players[player_num].cards_at_hand[card_slot_index];
        am_Players[player_num].cards_at_hand[card_slot_index] = -1;
        need_to_discard_card = 0;

        return true;
    } else {
        // cannot make this move
        return false;
    }
}

bool PlayCard(int player_num, int card_slot_num) {
    // check for valid card slot
    if (card_slot_num <= -1) return false;

    // can the card be played
    if (CanCardBePlayed(player_num, card_slot_num)) {
        // calc animation position and move speed
        int cards_at_hand = GetPlayerHandCardCount(current_player_num);
        int card_spacing = (LEGACY_UI_SIZE.w - (96 * cards_at_hand)) / (cards_at_hand + 1);

        anim_card_pos_playdiscard.x = am_Players[player_num].card_shift[card_slot_num].x + (card_slot_num * (card_spacing + 96) + card_spacing);
        anim_card_pos_playdiscard.y = am_Players[player_num].card_shift[card_slot_num].y + 327;

        anim_card_spd_playdiscard.x = (272 - (int)anim_card_pos_playdiscard.x) / 5;
        anim_card_spd_playdiscard.y = -30;  // (-150 / 5)

        // play sound and take resource cost
        ArcomageCard *pCard = &pCards[am_Players[player_num].cards_at_hand[card_slot_num]];
        ArcomageGame::playSound(23);
        am_Players[player_num].resource_bricks -= pCard->needed_bricks;
        am_Players[player_num].resource_beasts -= pCard->needed_beasts;
        am_Players[player_num].resource_gems -= pCard->needed_gems;

        // set anim card and remove from player
        played_card_id = am_Players[player_num].cards_at_hand[card_slot_num];
        am_Players[player_num].cards_at_hand[card_slot_num] = -1;

        return true;
    } else {
        // cannot make this move
        return false;
    }
}

bool CanCardBePlayed(int player_num, int hand_card_indx) {
    bool result = true;
    ArcomagePlayer *pPlayer = &am_Players[player_num];
    ArcomageCard *test_card = &pCards[pPlayer->cards_at_hand[hand_card_indx]];

    // test card conditions
    if (test_card->needed_quarry_level > pPlayer->quarry_level) result = false;
    if (test_card->needed_magic_level > pPlayer->magic_level) result = false;
    if (test_card->needed_zoo_level > pPlayer->zoo_level) result = false;
    if (test_card->needed_bricks > pPlayer->resource_bricks) result = false;
    if (test_card->needed_gems > pPlayer->resource_gems) result = false;
    if (test_card->needed_beasts > pPlayer->resource_beasts) result = false;

    return result;
}

void ApplyCardToPlayer(int player_num, int uCardID) {
#define APPLY_TO_PLAYER(PLAYER, ENEMY, FIELD, VAL, RES)   \
    if (VAL != 0) {                                       \
        if (VAL == 99) {                                  \
            if (PLAYER->FIELD < ENEMY->FIELD) {           \
                PLAYER->FIELD = ENEMY->FIELD;             \
                RES = ENEMY->FIELD - PLAYER->FIELD;       \
            }                                             \
        } else {                                          \
            PLAYER->FIELD += (signed int)(VAL);           \
            if (PLAYER->FIELD < 0) PLAYER->FIELD = 0;     \
            RES = (signed int)(VAL);                      \
        }                                                 \
    }

#define APPLY_TO_ENEMY(PLAYER, ENEMY, FIELD, VAL, RES) \
    APPLY_TO_PLAYER(ENEMY, PLAYER, FIELD, VAL, RES)

#define APPLY_TO_BOTH(PLAYER, ENEMY, FIELD, VAL, RES_P, RES_E) \
    if (VAL != 0) {                                            \
        if (VAL == 99) {                                       \
            if (PLAYER->FIELD != ENEMY->FIELD) {               \
                if (PLAYER->FIELD <= ENEMY->FIELD) {           \
                    PLAYER->FIELD = ENEMY->FIELD;              \
                    RES_P = ENEMY->FIELD - PLAYER->FIELD;      \
                } else {                                       \
                    ENEMY->FIELD = PLAYER->FIELD;              \
                    RES_E = PLAYER->FIELD - ENEMY->FIELD;      \
                }                                              \
            }                                                  \
        } else {                                               \
            PLAYER->FIELD += (signed int)(VAL);                \
            ENEMY->FIELD += (signed int)(VAL);                 \
            if (PLAYER->FIELD < 0) {                           \
                PLAYER->FIELD = 0;                             \
            }                                                  \
            if (ENEMY->FIELD < 0) {                            \
                ENEMY->FIELD = 0;                              \
            }                                                  \
            RES_P = (signed int)(VAL);                         \
            RES_E = (signed int)(VAL);                         \
        }                                                      \
    }

    ArcomagePlayer *player = &am_Players[player_num];
    int enemy_num = ((player_num + 1) % 2);
    ArcomagePlayer *enemy = &am_Players[enemy_num];
    ArcomageCard *pCard = &pCards[uCardID];

    int buildings_e = 0;
    int buildings_p = 0;
    int dmg_e = 0;
    int dmg_p = 0;
    int tower_e = 0;
    int tower_p = 0;
    int wall_e = 0;
    int wall_p = 0;

    int beasts_e = 0;
    int beasts_p = 0;
    int gems_e = 0;
    int gems_p = 0;
    int bricks_e = 0;
    int bricks_p = 0;
    int zoo_e = 0;
    int zoo_p = 0;
    int magic_e = 0;
    int magic_p = 0;
    int quarry_e = 0;
    int quarry_p = 0;

    switch (pCard->compare_param) {
        case CHECK_LESSER_QUARRY : // Mother Lode & Copping the Tech
            if (player->quarry_level < enemy->quarry_level)
                goto desired_effects;
            goto secondary_effects;
        case CHECK_LESSER_MAGIC: // Parity
            if (player->magic_level < enemy->magic_level) goto desired_effects;
            goto secondary_effects;
        case CHECK_LESSER_ZOO:
            if (player->zoo_level < enemy->zoo_level) goto desired_effects;
            goto secondary_effects;
        case CHECK_EQUAL_QUARRY:
            if (player->quarry_level == enemy->quarry_level) goto desired_effects;
            goto secondary_effects;
        case CHECK_EQUAL_MAGIC:
            if (player->magic_level == enemy->magic_level) goto desired_effects;
            goto secondary_effects;
        case CHECK_EQUAL_ZOO:
            if (player->zoo_level == enemy->zoo_level) goto desired_effects;
            goto secondary_effects;
        case CHECK_GREATER_QUARRY:
            if (player->quarry_level > enemy->quarry_level) goto desired_effects;
            goto secondary_effects;
        case CHECK_GREATER_MAGIC: // Unicorn
            if (player->magic_level > enemy->magic_level) goto desired_effects;
            goto secondary_effects;
        case CHECK_GREATER_ZOO:
            if (player->zoo_level > enemy->zoo_level) goto desired_effects;
            goto secondary_effects;
        case CHECK_NO_WALL: // Foundations
            if (!player->wall_height) goto desired_effects;
            goto secondary_effects;
        case CHECK_HAVE_WALL:
            if (player->wall_height) goto desired_effects;
            goto secondary_effects;
        case CHECK_ENEMY_HAS_NO_WALL: // Spizzer
            if (!enemy->wall_height) goto desired_effects;
            goto secondary_effects;
        case CHECK_ENEMY_HAS_WALL: // Corrosion Cloud
            if (enemy->wall_height) goto desired_effects;
            goto secondary_effects;
        case CHECK_LESSER_WALL:
            if (player->wall_height < enemy->wall_height) goto desired_effects;
            goto secondary_effects;
        case CHECK_LESSER_TOWER:
            if (player->tower_height < enemy->tower_height) goto desired_effects;
            goto secondary_effects;
        case CHECK_EQUAL_WALL:
            if (player->wall_height == enemy->wall_height) goto desired_effects;
            goto secondary_effects;
        case CHECK_EQUAL_TOWER:
            if (player->tower_height == enemy->tower_height) goto desired_effects;
            goto secondary_effects;
        case CHECK_GREATER_WALL: // Elven Archers
            if (player->wall_height > enemy->wall_height) goto desired_effects;
            goto secondary_effects;
        case CHECK_GREATER_TOWER:
            if (player->tower_height > enemy->tower_height) goto desired_effects;
            goto secondary_effects;
        default:
        desired_effects:
            num_actions_left =
                pCard->draw_extra_card_count + (pCard->field_30 == 1);
            num_cards_to_discard = pCard->draw_extra_card_count;
            for (char i = 0; i < pCard->draw_extra_card_count; i++)
                GetNextCardFromDeck(player_num);

            need_to_discard_card =
                GetPlayerHandCardCount(player_num) > minimum_cards_at_hand;

            APPLY_TO_PLAYER(player, enemy, quarry_level,
                            pCard->to_player_quarry_lvl, quarry_p);
            APPLY_TO_PLAYER(player, enemy, magic_level,
                            pCard->to_player_magic_lvl, magic_p);
            APPLY_TO_PLAYER(player, enemy, zoo_level, pCard->to_player_zoo_lvl,
                            zoo_p);
            APPLY_TO_PLAYER(player, enemy, resource_bricks,
                            pCard->to_player_bricks, bricks_p);
            APPLY_TO_PLAYER(player, enemy, resource_gems, pCard->to_player_gems,
                            gems_p);
            APPLY_TO_PLAYER(player, enemy, resource_beasts,
                            pCard->to_player_beasts, beasts_p);
            if (pCard->to_player_buildings) {
                dmg_p = ApplyDamageToBuildings(
                    player_num, (signed int)pCard->to_player_buildings);
                buildings_p = (signed int)pCard->to_player_buildings - dmg_p;
            }
            APPLY_TO_PLAYER(player, enemy, wall_height, pCard->to_player_wall,
                            wall_p);
            APPLY_TO_PLAYER(player, enemy, tower_height, pCard->to_player_tower,
                            tower_p);

            APPLY_TO_ENEMY(player, enemy, quarry_level,
                           pCard->to_enemy_quarry_lvl, quarry_e);
            APPLY_TO_ENEMY(player, enemy, magic_level,
                           pCard->to_enemy_magic_lvl, magic_e);
            APPLY_TO_ENEMY(player, enemy, zoo_level, pCard->to_enemy_zoo_lvl,
                           zoo_e);
            APPLY_TO_ENEMY(player, enemy, resource_bricks,
                           pCard->to_enemy_bricks, bricks_e);
            APPLY_TO_ENEMY(player, enemy, resource_gems, pCard->to_enemy_gems,
                           gems_e);
            APPLY_TO_ENEMY(player, enemy, resource_beasts,
                           pCard->to_enemy_beasts, beasts_e);
            if (pCard->to_enemy_buildings) {
                dmg_e = ApplyDamageToBuildings(
                    enemy_num, (signed int)pCard->to_enemy_buildings);
                buildings_e = (signed int)pCard->to_enemy_buildings - dmg_e;
            }
            APPLY_TO_ENEMY(player, enemy, wall_height, pCard->to_enemy_wall,
                           wall_e);
            APPLY_TO_ENEMY(player, enemy, tower_height, pCard->to_enemy_tower,
                           tower_e);

            APPLY_TO_BOTH(player, enemy, quarry_level,
                          pCard->to_pl_enm_quarry_lvl, quarry_p, quarry_e);
            APPLY_TO_BOTH(player, enemy, magic_level,
                          pCard->to_pl_enm_magic_lvl, magic_p, magic_e);
            APPLY_TO_BOTH(player, enemy, zoo_level, pCard->to_pl_enm_zoo_lvl,
                          zoo_p, zoo_e);
            APPLY_TO_BOTH(player, enemy, resource_bricks,
                          pCard->to_pl_enm_bricks, bricks_p, bricks_e);
            APPLY_TO_BOTH(player, enemy, resource_gems, pCard->to_pl_enm_gems,
                          gems_p, gems_e);
            APPLY_TO_BOTH(player, enemy, resource_beasts,
                          pCard->to_pl_enm_beasts, beasts_p, beasts_e);
            if (pCard->to_pl_enm_buildings) {
                dmg_p = ApplyDamageToBuildings(
                    player_num, (signed int)pCard->to_pl_enm_buildings);
                dmg_e = ApplyDamageToBuildings(
                    enemy_num, (signed int)pCard->to_pl_enm_buildings);
                buildings_p = (signed int)pCard->to_pl_enm_buildings - dmg_p;
                buildings_e = (signed int)pCard->to_pl_enm_buildings - dmg_e;
            }
            APPLY_TO_BOTH(player, enemy, wall_height, pCard->to_pl_enm_wall,
                          wall_p, wall_e);
            APPLY_TO_BOTH(player, enemy, tower_height, pCard->to_pl_enm_tower,
                          tower_p, tower_e);
            break;
        case CHECK_ALWAYS_SECONDARY:
        secondary_effects:
            num_actions_left = pCard->can_draw_extra_card2 + (pCard->field_4D == 1);
            num_cards_to_discard = pCard->can_draw_extra_card2;
            for (char i = 0; i < pCard->can_draw_extra_card2; i++)
                GetNextCardFromDeck(player_num);

            need_to_discard_card =
                GetPlayerHandCardCount(player_num) > minimum_cards_at_hand;

            APPLY_TO_PLAYER(player, enemy, quarry_level,
                            pCard->to_player_quarry_lvl2, quarry_p);
            APPLY_TO_PLAYER(player, enemy, magic_level,
                            pCard->to_player_magic_lvl2, magic_p);
            APPLY_TO_PLAYER(player, enemy, zoo_level, pCard->to_player_zoo_lvl2,
                            zoo_p);
            APPLY_TO_PLAYER(player, enemy, resource_bricks,
                            pCard->to_player_bricks2, bricks_p);
            APPLY_TO_PLAYER(player, enemy, resource_gems,
                            pCard->to_player_gems2, gems_p);
            APPLY_TO_PLAYER(player, enemy, resource_beasts,
                            pCard->to_player_beasts2, beasts_p);
            if (pCard->to_player_buildings2) {
                dmg_p = ApplyDamageToBuildings(
                    player_num, (signed int)pCard->to_player_buildings2);
                buildings_p = (signed int)pCard->to_player_buildings2 - dmg_p;
            }
            APPLY_TO_PLAYER(player, enemy, wall_height, pCard->to_player_wall2,
                            wall_p);
            APPLY_TO_PLAYER(player, enemy, tower_height,
                            pCard->to_player_tower2, tower_p);

            APPLY_TO_ENEMY(player, enemy, quarry_level,
                           pCard->to_enemy_quarry_lvl2, quarry_e);
            APPLY_TO_ENEMY(player, enemy, magic_level,
                           pCard->to_enemy_magic_lvl2, magic_e);
            APPLY_TO_ENEMY(player, enemy, zoo_level, pCard->to_enemy_zoo_lvl2,
                           zoo_e);
            APPLY_TO_ENEMY(player, enemy, resource_bricks,
                           pCard->to_enemy_bricks2, bricks_e);
            APPLY_TO_ENEMY(player, enemy, resource_gems, pCard->to_enemy_gems2,
                           gems_e);
            APPLY_TO_ENEMY(player, enemy, resource_beasts,
                           pCard->to_enemy_beasts2, beasts_e);
            if (pCard->to_enemy_buildings2) {
                dmg_e = ApplyDamageToBuildings(
                    enemy_num, (signed int)pCard->to_enemy_buildings2);
                buildings_e = (signed int)pCard->to_enemy_buildings2 - dmg_e;
            }
            APPLY_TO_ENEMY(player, enemy, wall_height, pCard->to_enemy_wall2,
                           wall_e);
            APPLY_TO_ENEMY(player, enemy, tower_height, pCard->to_enemy_tower2,
                           tower_e);

            APPLY_TO_BOTH(player, enemy, quarry_level,
                          pCard->to_pl_enm_quarry_lvl2, quarry_p, quarry_e);
            APPLY_TO_BOTH(player, enemy, magic_level,
                          pCard->to_pl_enm_magic_lvl2, magic_p, magic_e);
            APPLY_TO_BOTH(player, enemy, zoo_level, pCard->to_pl_enm_zoo_lvl2,
                          zoo_p, zoo_e);
            APPLY_TO_BOTH(player, enemy, resource_bricks,
                          pCard->to_pl_enm_bricks2, bricks_p, bricks_e);
            APPLY_TO_BOTH(player, enemy, resource_gems, pCard->to_pl_enm_gems2,
                          gems_p, gems_e);
            APPLY_TO_BOTH(player, enemy, resource_beasts,
                          pCard->to_pl_enm_beasts2, beasts_p, beasts_e);

            if (pCard->to_pl_enm_buildings2) {
                dmg_p = ApplyDamageToBuildings(
                    player_num, (signed int)pCard->to_pl_enm_buildings2);
                dmg_e = ApplyDamageToBuildings(
                    enemy_num, (signed int)pCard->to_pl_enm_buildings2);
                buildings_p = (signed int)pCard->to_pl_enm_buildings2 - dmg_p;
                buildings_e = (signed int)pCard->to_pl_enm_buildings2 - dmg_e;
            }
            APPLY_TO_BOTH(player, enemy, wall_height, pCard->to_pl_enm_wall2,
                          wall_p, wall_e);
            APPLY_TO_BOTH(player, enemy, tower_height, pCard->to_pl_enm_tower2,
                          tower_p, tower_e);
            break;
    }
    //  }


    // call sound if required
    if (quarry_p > 0 || quarry_e > 0) pArcomageGame->playSound(30);
    if (quarry_p < 0 || quarry_e < 0) pArcomageGame->playSound(31);
    if (magic_p > 0 || magic_e > 0) pArcomageGame->playSound(33);
    if (magic_p < 0 || magic_e < 0) pArcomageGame->playSound(34);
    if (zoo_p > 0 || zoo_e > 0) pArcomageGame->playSound(36);
    if (zoo_p < 0 || zoo_e < 0) pArcomageGame->playSound(37);
    if (bricks_p > 0 || bricks_e > 0) pArcomageGame->playSound(39);
    if (bricks_p < 0 || bricks_e < 0) pArcomageGame->playSound(40);
    if (gems_p > 0 || gems_e > 0) pArcomageGame->playSound(42);
    if (gems_p < 0 || gems_e < 0) pArcomageGame->playSound(43);
    if (beasts_p > 0 || beasts_e > 0) pArcomageGame->playSound(45u);
    if (beasts_p < 0 || beasts_e < 0) pArcomageGame->playSound(46);
    if (buildings_p || buildings_e || dmg_p || dmg_e) pArcomageGame->playSound(48);
    if (wall_p > 0 || wall_e > 0) pArcomageGame->playSound(49);
    if (wall_p < 0 || wall_e < 0) pArcomageGame->playSound(50);
    if (tower_p > 0 || tower_e > 0) pArcomageGame->playSound(52);
    if (tower_p < 0 || tower_e < 0) pArcomageGame->playSound(53);


    // call spark effect if required
    Pointi explos_coords;
    if (player_num) {
        if (quarry_p) {
            explos_coords.x = 573;
            explos_coords.y = 92;
            new_explosion_effect(&explos_coords, quarry_p);
        }
        if (quarry_e) {
            explos_coords.x = 26;
            explos_coords.y = 92;
            new_explosion_effect(&explos_coords, quarry_e);
        }
        if (magic_p) {
            explos_coords.x = 573;
            explos_coords.y = 164;
            new_explosion_effect(&explos_coords, magic_p);
        }
        if (magic_e) {
            explos_coords.x = 26;
            explos_coords.y = 164;
            new_explosion_effect(&explos_coords, magic_e);
        }
        if (zoo_p) {
            explos_coords.x = 573;
            explos_coords.y = 236;
            new_explosion_effect(&explos_coords, zoo_p);
        }
        if (zoo_e) {
            explos_coords.x = 26;
            explos_coords.y = 236;
            new_explosion_effect(&explos_coords, zoo_e);
        }
        if (bricks_p) {
            explos_coords.x = 563;
            explos_coords.y = 114;
            new_explosion_effect(&explos_coords, bricks_p);
        }
        if (bricks_e) {
            explos_coords.x = 16;
            explos_coords.y = 114;
            new_explosion_effect(&explos_coords, bricks_e);
        }
        if (gems_p) {
            explos_coords.x = 563;
            explos_coords.y = 186;
            new_explosion_effect(&explos_coords, gems_p);
        }
        if (gems_e) {
            explos_coords.x = 16;
            explos_coords.y = 186;
            new_explosion_effect(&explos_coords, gems_e);
        }
        if (beasts_p) {
            explos_coords.x = 563;
            explos_coords.y = 258;
            new_explosion_effect(&explos_coords, beasts_p);
        }
        if (beasts_e) {
            explos_coords.x = 16;
            explos_coords.y = 258;
            new_explosion_effect(&explos_coords, beasts_e);
        }
        if (wall_p) {
            explos_coords.x = 442;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, wall_p);
        }
        if (wall_e) {
            explos_coords.x = 180;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, wall_e);
        }
        if (tower_p) {
            explos_coords.x = 514;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, tower_p);
        }
        if (tower_e) {
            explos_coords.x = 122;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, tower_e);
        }
        if (dmg_p) {
            explos_coords.x = 442;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, dmg_p);
        }
        if (buildings_p) {
            explos_coords.x = 514;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, buildings_p);
        }
        if (dmg_e) {
            explos_coords.x = 180;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, dmg_e);
        }
        if (buildings_e) {
            explos_coords.x = 122;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, buildings_e);
        }
    } else {
        if (quarry_p) {
            explos_coords.x = 26;
            explos_coords.y = 92;
            new_explosion_effect(&explos_coords, quarry_p);
        }
        if (quarry_e) {
            explos_coords.x = 573;
            explos_coords.y = 92;
            new_explosion_effect(&explos_coords, quarry_e);
        }
        if (magic_p) {
            explos_coords.x = 26;
            explos_coords.y = 164;
            new_explosion_effect(&explos_coords, magic_p);
        }
        if (magic_e) {
            explos_coords.x = 573;
            explos_coords.y = 164;
            new_explosion_effect(&explos_coords, magic_e);
        }
        if (zoo_p) {
            explos_coords.x = 26;
            explos_coords.y = 236;
            new_explosion_effect(&explos_coords, zoo_p);
        }
        if (zoo_e) {
            explos_coords.x = 573;
            explos_coords.y = 236;
            new_explosion_effect(&explos_coords, zoo_e);
        }
        if (bricks_p) {
            explos_coords.x = 16;
            explos_coords.y = 114;
            new_explosion_effect(&explos_coords, bricks_p);
        }
        if (bricks_e) {
            explos_coords.x = 563;
            explos_coords.y = 114;
            new_explosion_effect(&explos_coords, bricks_e);
        }
        if (gems_p) {
            explos_coords.x = 16;
            explos_coords.y = 186;
            new_explosion_effect(&explos_coords, gems_p);
        }
        if (gems_e) {
            explos_coords.x = 563;
            explos_coords.y = 186;
            new_explosion_effect(&explos_coords, gems_e);
        }
        if (beasts_p) {
            explos_coords.x = 16;
            explos_coords.y = 258;
            new_explosion_effect(&explos_coords, beasts_p);
        }
        if (beasts_e) {
            explos_coords.x = 563;
            explos_coords.y = 258;
            new_explosion_effect(&explos_coords, beasts_e);
        }
        if (wall_p) {
            explos_coords.x = 180;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, wall_p);
        }
        if (wall_e) {
            explos_coords.x = 442;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, wall_e);
        }
        if (tower_p) {
            explos_coords.x = 122;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, tower_p);
        }
        if (tower_e) {
            explos_coords.x = 514;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, tower_e);
        }
        if (dmg_p) {
            explos_coords.x = 180;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, dmg_p);
        }
        if (buildings_p) {
            explos_coords.x = 122;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, buildings_p);
        }
        if (dmg_e) {
            explos_coords.x = 442;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, dmg_e);
        }
        if (buildings_e) {
            explos_coords.x = 514;
            explos_coords.y = 296;
            new_explosion_effect(&explos_coords, buildings_e);
        }
    }

#undef APPLY_TO_BOTH
#undef APPLY_TO_ENEMY
#undef APPLY_TO_PLAYER
}



int ApplyDamageToBuildings(int player_num, int damage) {
    int wall = am_Players[player_num].wall_height;
    int result = 0;

    if (wall >= -damage) {  // wall absorbs all damage
        result = damage;
        am_Players[player_num].wall_height += damage;
    } else {
        damage += wall;  // reduce damage by size of wall
        am_Players[player_num].wall_height = 0;
        result = -wall;
        am_Players[player_num].tower_height += damage;  // apply remaining to tower
    }

    if (am_Players[player_num].tower_height < 0)
        am_Players[player_num].tower_height = 0;

    return result;
}

void GameResultsApply() {
    int winner;               // esi@1
    int victory_type;         // edi@1
    int pl_resource;          // edx@25
    int en_resource;          // eax@28
    int tavern_num;  // eax@54

    winner = -1;
    victory_type = -1;
    // nullsub_1();

    // Check if a tower was built.
    if (am_Players[0].tower_height < max_tower_height &&
        am_Players[1].tower_height >=
            max_tower_height) {  // ours is not built, the enemy's is
        winner = 2;  // player 2 (the enemy) wins
        victory_type = 0;
    } else if (am_Players[0].tower_height >= max_tower_height &&
               am_Players[1].tower_height <
                   max_tower_height) {  // ours is built, the enemy's is not
        winner = 1;  // player 1 (us) wins
        victory_type = 0;
    } else if (am_Players[0].tower_height >= max_tower_height &&
               am_Players[1].tower_height >=
                   max_tower_height) {  // both are built
        if (am_Players[0].tower_height ==
            am_Players[1].tower_height) {  // equal height
            winner = 0;        // nobody wins
            victory_type = 4;  // draw
        } else {               // heights differ
            winner =
                (am_Players[0].tower_height <= am_Players[1].tower_height) +
                1;  // taller tower wins
            victory_type = 0;
        }
    }

    // Check if a tower was destroyed.
    if (am_Players[0].tower_height <= 0 &&
        am_Players[1].tower_height > 0) {  // ours is destroyed, the enemy's is not
        winner = 2;        // player 2 (the enemy) wins
        victory_type = 2;  // won by tower destruction
    } else if (am_Players[0].tower_height > 0 &&
               am_Players[1].tower_height <=
                   0) {  // the enemy's is destroyed, ours is not
        winner = 1;        // player 1 (us) wins
        victory_type = 2;  // won by tower destruction
    } else if (am_Players[0].tower_height <= 0 &&
               am_Players[1].tower_height <=
                   0) {  // both are destroyed
        if (am_Players[0].tower_height ==
            am_Players[1].tower_height) {  // equal tower height
            if (am_Players[0].wall_height ==
                am_Players[1].wall_height) {  // equal wall height
                winner = 0;
                victory_type = 4;
            } else {  // wall heights differ
                winner =
                    (am_Players[0].wall_height <= am_Players[1].wall_height) +
                    1;  // taller wall wins
                victory_type = 1;  // won on wall height tiebreak
            }
        } else {  // tower heights differ
            winner =
                (am_Players[0].tower_height <= am_Players[1].tower_height) +
                1;  // taller tower wins
            victory_type = 2;  // won by tower destruction
        }
    }

    // Check if the resource goal was reached.
    // Find player 1's (our) most plentiful resource.
    pl_resource =
        am_Players[0].resource_bricks;  // bricks are the most plentiful
    if (am_Players[0].resource_gems > am_Players[0].resource_bricks &&
        am_Players[0].resource_gems >
            am_Players[0].resource_beasts) {  // gems are the most plentiful
        pl_resource = am_Players[0].resource_gems;
    } else if (am_Players[0].resource_beasts > am_Players[0].resource_gems &&
               am_Players[0].resource_beasts >
                   am_Players[0].resource_bricks) {  // beasts are the most plentiful
        pl_resource = am_Players[0].resource_beasts;
    }

    // Find player 2's (the enemy's) most plentiful resource.
    en_resource =
        am_Players[1].resource_bricks;  // bricks are the most plentiful
    if (am_Players[1].resource_gems > am_Players[1].resource_bricks &&
        am_Players[1].resource_gems >
            am_Players[1].resource_beasts) {  // gems are the most plentiful
        en_resource = am_Players[1].resource_gems;
    } else if (am_Players[1].resource_beasts > am_Players[1].resource_gems &&
               am_Players[1].resource_beasts >
                   am_Players[1].resource_bricks) {  // beasts are the most plentiful
        en_resource = am_Players[1].resource_beasts;
    }

    // Compare the players' resources.
    if (winner == -1 && victory_type == -1) {  // no winner on towers
        if (pl_resource < max_resources_amount &&
            en_resource >=
                max_resources_amount) {  // the enemy reached the goal
            winner = 2;  // the enemy wins
            victory_type = 3;  // won by resource goal
        } else if (pl_resource >= max_resources_amount &&
                   en_resource <
                       max_resources_amount) {  // we reached the goal
            winner = 1;  // we win
            victory_type = 3;  // won by resource goal
        } else if (pl_resource >= max_resources_amount &&
                   en_resource >=
                       max_resources_amount) {  // both reached the goal
            if (pl_resource == en_resource) {  // equal resources
                winner = 0;        // nobody wins
                victory_type = 4;  // draw
            } else {
                winner = (pl_resource <= en_resource) +
                         1;  // whoever has more wins
                victory_type = 3;  // won by resource goal
            }
        }
    } else if (winner == 0 && victory_type == 4) {  // draw so far
        if (pl_resource != en_resource) {  // resources differ
            winner =
                (pl_resource <= en_resource) + 1;  // whoever has more wins
            victory_type =
                5;  // won on resource tiebreak
        } else {    // equal resources
            winner = 0;        // nobody wins
            victory_type = 4;  // draw
        }
    }

    pArcomageGame->_victoryType = victory_type;
    pArcomageGame->_gameWinner = winner;
    if (winner == 1) {
        HouseId houseId = window_SpeakInHouse->houseId();
        if (isArcomageTavern(houseId)) {
            if (!pParty->pArcomageWins[houseId]) {
                pParty->pArcomageWins[houseId] = 1;
                pParty->partyFindsGold(houseTable[houseId].fPriceMultiplier * 100, GOLD_RECEIVE_SHARE);
            }
        }

        // arcomage quest test
        tavern_num = 0;
        for (HouseId i : allArcomageTaverns()) {
            if (!pParty->pArcomageWins[i]) break;
            tavern_num++;
        }
        if (tavern_num == allArcomageTaverns().size())
            pParty->_questBits.set(QBIT_ARCOMAGE_CHAMPION);

        for (int i = 0; i < 4; ++i)
            if (!pParty->pCharacters[i]._achievedAwardsBits[AWARD_FINE])
                pParty->pCharacters[i]._achievedAwardsBits.set(AWARD_ARCOMAGE_WINS);
        ++pParty->uNumArcomageWins;
        if (pParty->uNumArcomageWins > 1000000)
            pParty->uNumArcomageWins = 1000000;
    } else {  // loss or draw
        for (int i = 0; i < 4; ++i)
            if (!pParty->pCharacters[i]._achievedAwardsBits[AWARD_FINE])
                pParty->pCharacters[i]._achievedAwardsBits.set(AWARD_ARCOMAGE_LOSES);
        ++pParty->uNumArcomageLoses;
        if (pParty->uNumArcomageLoses > 1000000)
            pParty->uNumArcomageLoses = 1000000;
    }
}

void ArcomageGame::PrepareArcomage() {
    // TODO(pskelton): stop audio comment?
    // stop all audio

    // load in background pic, the first frame draws it alone
    pArcomageGame->pGameBackground = assets->getIcon("layout.pcx");
    pArcomageGame->_phase = ARCOMAGE_LOADING;
    pArcomageGame->_inputTaken = false;
}

void SetStartConditions() {
    const ArcomageStartConditions *st_cond;
    st_cond = &start_conditions[window_SpeakInHouse->houseId()];

    // set start conditions
    start_tower_height = st_cond->tower_height;
    start_wall_height = st_cond->wall_height;
    start_quarry_level = st_cond->quarry_level - 1;
    start_magic_level = st_cond->magic_level - 1;
    start_zoo_level = st_cond->zoo_level - 1;
    start_bricks_amount = st_cond->bricks_amount;
    start_gems_amount = st_cond->gems_amount;
    start_beasts_amount = st_cond->beasts_amount;
    // win conditions
    max_tower_height = st_cond->max_tower;
    max_resources_amount = st_cond->max_resources;
    // opponent skill level
    opponent_mastery = st_cond->mastery_lvl;

    // bonus acts as min level
    minimum_cards_at_hand = 5;
    quarry_bonus = 1;
    magic_bonus = 1;
    zoo_bonus = 1;
}

void am_DrawText(std::string_view str, Pointi *pXY) {
    GUIWindow::DrawText(assets->pFontComic.get(), {pXY->x, pXY->y - ((assets->pFontComic->GetHeight() - 3) / 2) + 3}, colorTable.White, str, pPrimaryWindow->frameRect);
}

void DrawRect(Recti *pRect, Color uColor, char bSolidFill) {
    if (bSolidFill) {
        render->FillRect(*pRect, uColor);
    } else {
        render->BeginLines2D();
        render->RasterLine2D(pRect->topLeft(), pRect->topRight(), uColor);
        render->RasterLine2D(pRect->topRight(), pRect->bottomRight(), uColor);
        render->RasterLine2D(pRect->bottomRight(), pRect->bottomLeft(), uColor);
        render->RasterLine2D(pRect->bottomLeft(), pRect->topLeft(), uColor);
        render->EndLines2D();
    }
}
