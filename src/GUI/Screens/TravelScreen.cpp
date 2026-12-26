#include "TravelScreen.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include <optional>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Timer.h"

#include "GUI/GUIEnums.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "OpenScreens.h"
#include "TransitionScreen.h"

void TravelScreen::escape() {
    PlayButtonClickSound();
    pParty->pos.x = std::clamp(pParty->pos.x, -maxPartyAxisDistance, maxPartyAxisDistance);
    pParty->pos.y = std::clamp(pParty->pos.y, -maxPartyAxisDistance, maxPartyAxisDistance);
    pMediaPlayer->Unload();
    DialogueEnding();
    onEscape();
}

TravelScreen::TravelScreen() : TransitionScreen(SCREEN_CHANGE_LOCATION) {
    std::string hint;

    if (engine->_currentLoadedMapId != MAP_INVALID) {
        hint = localization->format(LSTR_LEAVE_S, pMapTable->pInfos[engine->_currentLoadedMapId].name);
    } else {
        hint = localization->str(LSTR_EXIT_DIALOGUE);
    }

    createButtons(assets->getIcon("outside"), TRANSITION_ICON_UNFRAMED, hint, std::string(localization->str(LSTR_STAY_IN_THIS_AREA)));

    MapId destinationMap = pOutdoor->getTravelDestination(pParty->pos.x, pParty->pos.y).map();
    assert(destinationMap != MAP_INVALID);
    std::string text;
    if (getTravelTime() == 1) {
        text = localization->format(LSTR_IT_WILL_TAKE_D_DAY_TO_CROSS_TO_S, 1, pMapTable->pInfos[destinationMap].name);
    } else {
        text = localization->format(LSTR_IT_WILL_TAKE_D_DAYS_TO_TRAVEL_TO_S, getTravelTime(), pMapTable->pInfos[destinationMap].name);
    }
    text += "\n \n";
    text += localization->format(LSTR_DO_YOU_WISH_TO_LEAVE_S_1, pMapTable->pInfos[engine->_currentLoadedMapId].name);
    setTexts(pMapTable->pInfos[destinationMap].name, text);
}

static void travelByFoot() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    MapDestination travelDestination = pOutdoor->getTravelDestination(pParty->pos.x, pParty->pos.y);
    if (!engine->IsUnderwater() && pParty->bFlying || travelDestination.map() == MAP_INVALID) {
        PlayButtonClickSound();
        pParty->pos.x = std::clamp(pParty->pos.x, -maxPartyAxisDistance, maxPartyAxisDistance);
        pParty->pos.y = std::clamp(pParty->pos.y, -maxPartyAxisDistance, maxPartyAxisDistance);
        DialogueEnding();
    } else {
        DialogueEnding();
        pAudioPlayer->stopSounds();
        gameTimer->setPaused(true);
        autoSave();
        uGameState = GAME_STATE_CHANGE_LOCATION;
        engine->_pendingTransition = travelDestination;
        // TODO(Nik-RE-dev): rest and heal uncoditionally even if party does not have food?
        restAndHeal(Duration::fromDays(getTravelTime()));
        if (pParty->GetFood() > 0) {
            pParty->restAndHeal();
            if (pParty->GetFood() < getTravelTime()) {
                for (Character &character : pParty->pCharacters)
                    character.SetCondition(CONDITION_WEAK, 0);
                ++pParty->days_played_without_rest;
            }
            pParty->TakeFood(getTravelTime());
        } else {
            for (Character &character : pParty->pCharacters)
                character.SetCondition(CONDITION_WEAK, 0);
            ++pParty->days_played_without_rest;
        }
    }
}

void TravelScreen::confirm() {
    travelByFoot();
}
