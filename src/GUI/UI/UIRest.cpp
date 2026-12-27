#include <cassert>
#include <memory>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"
#include "Engine/Timer.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/MapTable.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UIStatusBar.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Logger/Logger.h"

std::shared_ptr<GraphicsImage> rest_ui_btn_4;
std::shared_ptr<GraphicsImage> rest_ui_btn_exit;
std::shared_ptr<GraphicsImage> rest_ui_btn_3;
std::shared_ptr<GraphicsImage> rest_ui_btn_1;
std::shared_ptr<GraphicsImage> rest_ui_btn_2;
std::shared_ptr<GraphicsImage> rest_ui_restmain;

std::shared_ptr<GraphicsImage> rest_ui_sky_frame_current;

int foodRequiredToRest;
Duration remainingRestTime;
RestType currentRestType;

static void prepareToLoadRestUI() {
    if (current_screen_type != SCREEN_GAME) {
        pGUIWindow_CurrentMenu = nullptr;
        current_screen_type = SCREEN_GAME;
    }
    gameTimer->setPaused(true);
    if (currentRestType != REST_HEAL)
        new OnButtonClick({518, 450}, {0, 0}, pBtn_Rest);
    remainingRestTime = Duration();
    currentRestType = REST_NONE;
}

static void calculateRequiredFood() {
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        foodRequiredToRest = pOutdoor->getNumFoodRequiredToRestInCurrentPos(pParty->pos);
    } else {
        foodRequiredToRest = 2;
    }

    if (PartyHasDragon())
        ++foodRequiredToRest;

    if (CheckHiredNPCSpeciality(NPC_PROFESSION_PORTER))
        --foodRequiredToRest;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_QUARTER_MASTER))
        foodRequiredToRest -= 2;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_GYPSY))
        --foodRequiredToRest;
    if (foodRequiredToRest < 1)
        foodRequiredToRest = 1;
    if (engine->_currentLoadedMapId == MAP_CASTLE_HARMONDALE && pParty->_questBits[QBIT_HARMONDALE_REBUILT])
        foodRequiredToRest = 0;
}

GUIWindow_Rest::GUIWindow_Rest()
    : GUIWindow(WINDOW_REST, {0, 0}, render->GetRenderDimensions()) {
    prepareToLoadRestUI();
    calculateRequiredFood();

    current_screen_type = SCREEN_REST;

    hourglassLoopTimer = 0_ticks;
    rest_ui_restmain = assets->getIcon("restmain");
    rest_ui_btn_1 = assets->getIcon("restb1");
    rest_ui_btn_2 = assets->getIcon("restb2");
    rest_ui_btn_3 = assets->getIcon("restb3");
    rest_ui_btn_4 = assets->getIcon("restb4");
    rest_ui_btn_exit = assets->getIcon("restexit");

    OutdoorLocation::LoadActualSkyFrame();

    pButton_RestUI_Exit = CreateButton({280, 297}, {154, 37}, BUTTON_TYPE_NORMAL, 0, UIMSG_ExitRest, 0, INPUT_ACTION_INVALID, "", {rest_ui_btn_exit});
    pButton_RestUI_Main = CreateButton("Rest_RestAndHeal", {24, 154}, {225, 37}, BUTTON_TYPE_NORMAL, 0, UIMSG_Rest8Hour, 0, INPUT_ACTION_REST_HEAL, "", {rest_ui_btn_4});
    pButton_RestUI_WaitUntilDawn = CreateButton("Rest_WaitTillDawn", {61, 232}, {154, 33}, BUTTON_TYPE_NORMAL, 0, UIMSG_WaitTillDawn, 0, INPUT_ACTION_REST_WAIT_TILL_DAWN, "", {rest_ui_btn_1});
    pButton_RestUI_Wait1Hour = CreateButton("Rest_Wait1Hour", {61, 264}, {154, 33}, BUTTON_TYPE_NORMAL, 0, UIMSG_Wait1Hour, 0, INPUT_ACTION_REST_WAIT_1_HOUR, "", {rest_ui_btn_2});
    pButton_RestUI_Wait5Minutes = CreateButton({61, 296}, {154, 33}, BUTTON_TYPE_NORMAL, 0, UIMSG_Wait5Minutes, 0, INPUT_ACTION_REST_WAIT_5_MINUTES, "", {rest_ui_btn_3});
}

void GUIWindow_Rest::Update() {
    GUIButton tmp_button;

    int liveCharacters = 0;
    for (Character &player : pParty->pCharacters)
        if (!player.IsDead() && !player.IsEradicated() && player.health > 0)
            ++liveCharacters;

    if (liveCharacters) {
        render->DrawQuad2D(rest_ui_restmain, {8, 8});
        render->DrawQuad2D(rest_ui_sky_frame_current, {16, 26});

        hourglassLoopTimer += gameTimer->dt();
        if (hourglassLoopTimer >= Duration::fromRealtimeSeconds(4))
            hourglassLoopTimer = 0_ticks;

        int hourglass_icon_idx = (int)floorf(((double)hourglassLoopTimer.ticks() / 512.0 * 120.0) + 0.5f) % 256 + 1;
        if (hourglass_icon_idx >= 120)
            hourglass_icon_idx = 1;

        render->DrawQuad2D(assets->getIcon(fmt::format("hglas{:03}", hourglass_icon_idx)), {267, 159});

        tmp_button.rect = Recti(24, 154, 171, 37);
        tmp_button.pParent = pButton_RestUI_WaitUntilDawn->pParent;
        tmp_button.DrawLabel(localization->str(LSTR_REST_HEAL_8_HOURS), assets->pFontCreate.get(), colorTable.Diesel, colorTable.StarkWhite);
        tmp_button.pParent = 0;

        auto str1 = fmt::format("\r408{}", foodRequiredToRest);
        GUIWindow::DrawText(assets->pFontCreate.get(), {0, 164}, colorTable.Diesel, str1, pGUIWindow_CurrentMenu->frameRect, 0, colorTable.StarkWhite);

        pButton_RestUI_WaitUntilDawn->DrawLabel(localization->str(LSTR_WAIT_UNTIL_DAWN), assets->pFontCreate.get(), colorTable.Diesel, colorTable.StarkWhite);
        pButton_RestUI_Wait1Hour->DrawLabel(localization->str(LSTR_WAIT_1_HOUR), assets->pFontCreate.get(), colorTable.Diesel, colorTable.StarkWhite);
        pButton_RestUI_Wait5Minutes->DrawLabel(localization->str(LSTR_WAIT_5_MINUTES), assets->pFontCreate.get(), colorTable.Diesel, colorTable.StarkWhite);
        pButton_RestUI_Exit->DrawLabel(localization->str(LSTR_EXIT_REST), assets->pFontCreate.get(), colorTable.Diesel, colorTable.StarkWhite);
        tmp_button.rect = Recti(45, 199, 185, 30);

        tmp_button.pParent = pButton_RestUI_WaitUntilDawn->pParent;
        tmp_button.DrawLabel(localization->str(LSTR_WAIT_WITHOUT_HEALING), assets->pFontCreate.get(), colorTable.Diesel, colorTable.StarkWhite);
        tmp_button.pParent = 0;

        CivilTime time = pParty->GetPlayingTime().toCivilTime();

        std::string str2 = fmt::format("{}:{:02} {}", time.hourAmPm, time.minute, localization->amPm(time.isPm));
        DrawText(assets->pFontCreate.get(), {368, 168}, colorTable.Diesel, str2, pGUIWindow_CurrentMenu->frameRect, 0, colorTable.StarkWhite);
        std::string str3 = fmt::format("{}\r190{}", localization->str(LSTR_DAY_CAPITALIZED), time.day);
        DrawText(assets->pFontCreate.get(), {350, 190}, colorTable.Diesel, str3, pGUIWindow_CurrentMenu->frameRect, 0, colorTable.StarkWhite);
        std::string str4 = fmt::format("{}\r190{}", localization->str(LSTR_MONTH), time.month);
        DrawText(assets->pFontCreate.get(), {350, 222}, colorTable.Diesel, str4, pGUIWindow_CurrentMenu->frameRect, 0, colorTable.StarkWhite);
        std::string str5 = fmt::format("{}\r190{}", localization->str(LSTR_YEAR), time.year);
        DrawText(assets->pFontCreate.get(), {350, 254}, colorTable.Diesel, str5, pGUIWindow_CurrentMenu->frameRect, 0, colorTable.StarkWhite);
        if (currentRestType != REST_NONE)
            Party::restOneFrame();
    } else {
        new OnCancel(pButton_RestUI_Exit->rect.topLeft(), {0, 0}, pButton_RestUI_Exit, localization->str(LSTR_EXIT_REST));
    }
}

void openRest() {
    engine->_messageQueue->clear();
    // toggle
    //if (current_screen_type == SCREEN_REST) {
    //    engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
    //    return;
    //}
    if (current_screen_type != SCREEN_GAME) return;
    closeTargetedSpellWindow();

    if (CheckActors_proximity()) {
        if (pParty->bTurnBasedModeOn) {
            engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_IN_TURN_BASED_MODE);
            return;
        }

        if (pParty->uFlags & (PARTY_FLAG_AIRBORNE | PARTY_FLAG_STANDING_ON_WATER)) { // airbourne or on water
            engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_HERE);
        } else {
            engine->_statusBar->setEvent(LSTR_THERE_ARE_HOSTILE_ENEMIES_NEAR);
        }

        if (!pParty->hasActiveCharacter()) return;
        pParty->activeCharacter().playReaction(SPEECH_CANT_REST_HERE);
        return;
    }
    if (pParty->bTurnBasedModeOn) {
        engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_IN_TURN_BASED_MODE);
        return;
    }

    if (!(pParty->uFlags & (PARTY_FLAG_AIRBORNE | PARTY_FLAG_STANDING_ON_WATER))) {
        pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_Rest>();
        return;
    } else {
        if (pParty->uFlags & PARTY_FLAG_AIRBORNE)
            MM_TRACE("Party is airborne");
        if (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER)
            MM_TRACE("Party on water");
    }

    if (pParty->bTurnBasedModeOn) {
        engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_IN_TURN_BASED_MODE);
        return;
    }

    if (pParty->uFlags & (PARTY_FLAG_AIRBORNE | PARTY_FLAG_STANDING_ON_WATER)) {
        engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_HERE);
    } else {
        engine->_statusBar->setEvent(LSTR_THERE_ARE_HOSTILE_ENEMIES_NEAR);
    }

    if (!pParty->hasActiveCharacter()) return;
    pParty->activeCharacter().playReaction(SPEECH_CANT_REST_HERE);
}

void startRestAndHeal() {
    if (currentRestType != REST_NONE) {
        engine->_statusBar->setEvent(LSTR_YOU_ARE_ALREADY_RESTING);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    if (pParty->GetFood() < foodRequiredToRest) {
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_FOOD_TO_REST);
        if (pParty->hasActiveCharacter() && pParty->activeCharacter().CanAct())
            pParty->activeCharacter().playReaction(SPEECH_NOT_ENOUGH_FOOD);
    } else {
        for (Character &character : pParty->pCharacters)
            character.conditions.set(CONDITION_SLEEP, pParty->GetPlayingTime());
        MapId mapIdx = engine->_currentLoadedMapId;
        assert(mapIdx != MAP_INVALID);
        const MapData &mapData = pMapTable->pInfos[mapIdx];

        // Encounters when resting
        if ((grng->random(100) + 1) <= mapData.encounterChance && !engine->config->debug.NoActors.value()) {
            int encRand = grng->random(100) + 1;
            int encounterIndex;
            if (encRand <= mapData.encounters[0].chance) {
                encounterIndex = 0;
            } else if (encRand <= mapData.encounters[0].chance + mapData.encounters[1].chance) {
                encounterIndex = 1;
            } else {
                encounterIndex = 2;
            }

            if (SpawnEncounterMonsters(mapData, encounterIndex)) {
                pParty->pCharacters[grng->random(pParty->pCharacters.size())].conditions.reset(CONDITION_SLEEP);
                Rest(Duration::fromHours(1) + Duration::fromMinutes(grng->random(6)));
                remainingRestTime = Duration();
                currentRestType = REST_NONE;

                engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
                engine->_statusBar->setEvent(LSTR_ENCOUNTER);
                pAudioPlayer->playUISound(SOUND_encounter);
                return;
            }
        }

        pParty->TakeFood(foodRequiredToRest);
        remainingRestTime = Duration::fromHours(8);
        currentRestType = REST_HEAL;
        pParty->restAndHeal();
        pParty->days_played_without_rest = 0;
        for (Character &character : pParty->pCharacters)
            character.conditions.set(CONDITION_SLEEP, Time::fromTicks(1));
    }
}

void wait5Minutes() {
    if (currentRestType == REST_HEAL) {
        engine->_statusBar->setEvent(LSTR_YOU_ARE_ALREADY_RESTING);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    new OnButtonClick(pButton_RestUI_Wait5Minutes->rect.topLeft(), {0, 0}, pButton_RestUI_Wait5Minutes,
        localization->str(LSTR_WAIT_5_MINUTES));
    currentRestType = REST_WAIT;
    remainingRestTime = Duration::fromMinutes(5);
}

void wait1Hour() {
    if (currentRestType == REST_HEAL) {
        engine->_statusBar->setEvent(LSTR_YOU_ARE_ALREADY_RESTING);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    new OnButtonClick(pButton_RestUI_Wait1Hour->rect.topLeft(), {0, 0}, pButton_RestUI_Wait1Hour,
        localization->str(LSTR_WAIT_1_HOUR));
    currentRestType = REST_WAIT;
    remainingRestTime = Duration::fromHours(1);
}

void waitTillDawn() {
    if (currentRestType == REST_HEAL) {
        engine->_statusBar->setEvent(LSTR_YOU_ARE_ALREADY_RESTING);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    new OnButtonClick(pButton_RestUI_WaitUntilDawn->rect.topLeft(), {0, 0}, pButton_RestUI_WaitUntilDawn,
                       localization->str(LSTR_WAIT_UNTIL_DAWN));
    currentRestType = REST_WAIT;
    remainingRestTime = timeUntilDawn();
}
