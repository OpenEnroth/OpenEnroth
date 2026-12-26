#include "EntryExitScreen.h"

#include <cassert>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/TransitionTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/Houses/HouseScreen.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Library/Logger/Logger.h"

#include "Utility/String/Ascii.h"

#include "TransitionScreen.h"

/**
 * all locations which should have special tranfer message:
 * dragon caves, markham, bandit cave, haunted mansion,
 * barrow 7, barrow 9, barrow 10, setag tower,
 * wromthrax cave, toberti, hidden tomb
 * TODO(Nik-RE-dev): Use location enums here.
 */
std::array<std::string, 11> specialTransferMessageLocationNames = {
    "mdt12.blv", "d18.blv",   "mdt14.blv", "d37.blv",
    "mdk01.blv", "mdt01.blv", "mdr01.blv", "mdt10.blv",
    "mdt09.blv", "mdt15.blv", "mdt11.blv"};

/**
 * @offset 0x444810
 * @return Index of special transfer message, 0 otherwise
 */
int getSpecialTransferMessageIndex(std::string_view locationName) {
    for (unsigned i = 0; i < specialTransferMessageLocationNames.size(); ++i)
        if (ascii::noCaseEquals(locationName, specialTransferMessageLocationNames[i]))
            return i + 1;
    return 0;
}

void EntryExitScreen::escape() {
    PlayButtonClickSound();
    if (uCurrentHouse_Animation == 153) // TODO(Nik-RE-dev): what is this? Btw, 153 == HOUSE_EARTH_GUILD_STONE_CITY.
        playHouseSound(HOUSE_EARTH_GUILD_STONE_CITY, HOUSE_SOUND_MAGIC_GUILD_MEMBERS_ONLY);
    pMediaPlayer->Unload();
    if (npcIdToDismissAfterDialogue) {
        pParty->hirelingScrollPosition = 0;
        pNPCStats->pNPCData[npcIdToDismissAfterDialogue].flags &= ~NPC_HIRED;
        pParty->CountHirelings();
        npcIdToDismissAfterDialogue = 0;
    }
    DialogueEnding();
    onEscape();
}

//----- (00444839) --------------------------------------------------------
EntryExitScreen::EntryExitScreen(HouseId transitionHouse, unsigned exit_pic_id, const MapDestination &destination, std::string_view locationName,
                                                     EvtContinuation continuation)
    : TransitionScreen(SCREEN_INPUT_BLV), _destination(destination), _continuation(continuation) {
    std::string hint;

    _transitionStringId = std::to_underlying(transitionHouse); // TODO(Nik-RE-dev): is this correct?

    _mapName = locationName;

    // animation or special transfer message
    if (transitionHouse != HOUSE_INVALID || getSpecialTransferMessageIndex(locationName)) {
        // TODO(Nik-RE-dev): if message is special then no video when entering indoor?
        if (!getSpecialTransferMessageIndex(locationName))
            pMediaPlayer->OpenHouseMovie(pAnimatedRooms[houseTable[transitionHouse].uAnimationID].video_name);

        std::string destMap = std::string(locationName);
        if (locationName[0] == '0')
            destMap = pMapTable->pInfos[engine->_currentLoadedMapId].fileName;
        if (pMapTable->GetMapInfo(destMap) != MAP_INVALID) {
            hint = localization->format(LSTR_ENTER_S, pMapTable->pInfos[pMapTable->GetMapInfo(destMap)].name);
        } else {
            hint = localization->str(LSTR_EXIT_DIALOGUE);
            playHouseSound(transitionHouse, HOUSE_SOUND_GENERAL_GREETING);
        }
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && pParty->hasActiveCharacter() && pParty->GetRedOrYellowAlert())
            pParty->activeCharacter().playReaction(SPEECH_LEAVE_DUNGEON);
        if (getSpecialTransferMessageIndex(locationName))
            _transitionStringId = getSpecialTransferMessageIndex(locationName);
    } else if (!getSpecialTransferMessageIndex(locationName)) { // transfer to outdoors - no special message
        if (engine->_currentLoadedMapId != MAP_INVALID) {
            hint = localization->format(LSTR_LEAVE_S, pMapTable->pInfos[engine->_currentLoadedMapId].name);
        } else {
            hint = localization->str(LSTR_EXIT_DIALOGUE);
        }
        playHouseSound(transitionHouse, HOUSE_SOUND_GENERAL_GREETING);
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && pParty->hasActiveCharacter() && pParty->GetRedOrYellowAlert())
            pParty->activeCharacter().playReaction(SPEECH_LEAVE_DUNGEON);
    }

    createButtons(assets->getIcon(pHouse_ExitPictures[exit_pic_id]), TRANSITION_ICON_FRAMED, hint, std::string(localization->str(LSTR_CANCEL)));

    MapId map_id = engine->_currentLoadedMapId;
    if (pMovie_Track || getSpecialTransferMessageIndex(_mapName))
        map_id = pMapTable->GetMapInfo(_mapName);

    std::string text;
    if (_transitionStringId) {
        text = pTransitionStrings[_transitionStringId];
    } else if (map_id != MAP_INVALID) {
        text = localization->format(LSTR_DO_YOU_WISH_TO_LEAVE_S_2, pMapTable->pInfos[map_id].name);
    } else {
        MM_ERROR("Troubles in da house");
    }
    setTexts(pMapTable->pInfos[map_id].name, text);
}

/**
 * Enters or leaves a place as the question asked, closing the question's screen.
 *
 * @param destination                   Where the party goes, or no map to stay.
 * @param continuation                  Event to resume when the party stays.
 */
static void enterOrLeave(MapDestination destination, EvtContinuation continuation) {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);

    if (pMovie_Track)
        pMediaPlayer->Unload();
    DialogueEnding();
    onEscape();

    bool stayingPut = false;
    if (destination.map() != MAP_INVALID) {
        bool leavingArena = engine->_currentLoadedMapId == MAP_ARENA;
        onMapLeave(); // Can open a movie.
        startMapTransition(destination);
        if (leavingArena)
            pParty->GetPlayingTime() += Duration::fromDays(4);
    } else if (std::optional<PartyPlacement> placement = destination.resolvePlacement()) {
        placeParty(*placement);
    } else {
        stayingPut = true;
    }

    PlayButtonClickSound();
    if (stayingPut)
        runEvent(continuation.context, continuation.step); // Can open another dialogue, so nothing may run after it.
}

void EntryExitScreen::confirm() {
    assert(pDialogueWindow.get() == this);
    enterOrLeave(_destination, _continuation);
}
