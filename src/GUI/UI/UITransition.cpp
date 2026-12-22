#include "UITransition.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/AssetsManager.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/Timer.h"
#include "Engine/Tables/TransitionTable.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIDialogue.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Library/Logger/Logger.h"
#include "Library/Signals/DeferredCalls.h"

#include "Utility/String/Ascii.h"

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

GUIWindow_Transition::GUIWindow_Transition(WindowType windowType, ScreenType screenType) : GameScreenOverlay(windowType, CHARACTERS_INACTIVE) {
    gameTimer->setPaused(true);

    prev_screen_type = current_screen_type;
    current_screen_type = screenType;
}

GUIWindow_Transition::~GUIWindow_Transition() {
    // -----------------------------------------
    // 0041C26A void GUIWindow::Release --- part
    // pVideoPlayer->Unload();
    current_screen_type = prev_screen_type;
}

void GUIWindow_Transition::createButtons(std::shared_ptr<GraphicsImage> icon, TransitionIconFrame frame, const std::string &okHint,
                                         const std::string &cancelHint) {
    this->sHint = okHint;

    showColumnTablet();

    _icon.setPortrait(std::move(icon), frame == TRANSITION_ICON_FRAMED);
    _icon.button().setAction(INPUT_ACTION_INTERACT);
    _icon.button().setHint(okHint);
    columnTop().addChild(&_icon, {pNPCPortraits_x[0][0] - 468 - 4, pNPCPortraits_y[0][0] - 4});
    for (Label *label : {&_title, &_text}) {
        label->setFont(assets->pFontCreate.get());
        label->setColor(colorTable.White);
        label->setWordWrap(true);
        label->setAlignment(LABEL_ALIGN_CENTER);
    }
    _title.setFixedWidth(126);
    _text.setFixedWidth(SIDE_TEXT_BOX_WIDTH);
    _text.setFixedHeight(212);
    columnTop().addChild(&_title, {25, 4});
    columnBody().addChild(&_text, {16, 101});

    _no.setId("Transition_No");
    _no.setAction(INPUT_ACTION_TRANSITION_NO);
    _no.setHint(cancelHint);
    _no.setSize({75, 33});
    _no.setImage(dialogue_ui_x_x_u, {0, 6});
    _yes.setId("Transition_Yes");
    _yes.setAction(INPUT_ACTION_TRANSITION_YES);
    _yes.setHint(okHint);
    _yes.setSize({75, 33});
    _yes.setImage(dialogue_ui_x_ok_u, {0, 6});
    columnBottom().addChild(&_yes, {8, 93});
    columnBottom().addChild(&_no, {88, 93});

    // A house movie plays in the middle of the 3D view. Without one, the whole 3D view says yes.
    _viewButton.setId("Transition_View");
    _viewButton.setHint(okHint);
    if (pMovie_Track) {
        _viewButton.setSize({460, 344});
        view().setSize({460, 344});
        setViewFrameStyle(VIEW_FRAME_STONE);
        setHidesWorld(true);
        view().addChild(&_movie, {0, 0});
        view().addChild(&_viewButton, {0, 0});
    } else {
        world().addChild(&_viewButton, 0, 0);
    }

    for (Button *button : {&_no, &_yes, &_icon.button(), &_viewButton})
        addWidgetButton(button);
    for (Button *button : {&_yes, &_icon.button(), &_viewButton})
        button->clicked().connect(this, [this] { confirm(); });
    _no.clicked().connect(this, [this] { cancel(); });
}

void GUIWindow_Transition::setTexts(std::string_view title, std::string_view text) {
    _title.setText(std::string(title));
    _title.setVisible(!title.empty());
    _text.setText(std::string(text));
    _text.setVisible(!text.empty());
}

static void stayAfterTravelQuestion() {
    back_to_game();
    deferredCalls().clearInput();
    PlayButtonClickSound();
    pParty->pos.x = std::clamp(pParty->pos.x, -maxPartyAxisDistance, maxPartyAxisDistance);
    pParty->pos.y = std::clamp(pParty->pos.y, -maxPartyAxisDistance, maxPartyAxisDistance);
    pMediaPlayer->Unload();
    DialogueEnding();
    onEscape();
}

GUIWindow_Travel::GUIWindow_Travel() : GUIWindow_Transition(WINDOW_TRAVEL, SCREEN_CHANGE_LOCATION) {
    std::string hint;

    if (engine->_currentLoadedMapId != MAP_INVALID) {
        hint = localization->format(LSTR_LEAVE_S, pMapTable->pInfos[engine->_currentLoadedMapId].name);
    } else {
        hint = localization->str(LSTR_EXIT_DIALOGUE);
    }

    createButtons(assets->getIcon("outside"), TRANSITION_ICON_UNFRAMED, hint, std::string(localization->str(LSTR_STAY_IN_THIS_AREA)));
}

void GUIWindow_Travel::Update() {
    MapId destinationMap = pOutdoor->getTravelDestination(pParty->pos.x, pParty->pos.y).map();
    if (destinationMap == MAP_INVALID) {
        setTexts({}, {});
    } else {
        std::string str;
        if (getTravelTime() == 1) {
            str = localization->format(LSTR_IT_WILL_TAKE_D_DAY_TO_CROSS_TO_S, 1, pMapTable->pInfos[destinationMap].name);
        } else {
            str = localization->format(LSTR_IT_WILL_TAKE_D_DAYS_TO_TRAVEL_TO_S, getTravelTime(), pMapTable->pInfos[destinationMap].name);
        }
        str += "\n \n";
        str += localization->format(LSTR_DO_YOU_WISH_TO_LEAVE_S_1, pMapTable->pInfos[engine->_currentLoadedMapId].name);
        setTexts(pMapTable->pInfos[destinationMap].name, str);
    }
    GameScreenOverlay::Update();
}

bool GUIWindow_Travel::escape() {
    stayAfterTravelQuestion(); // Destroys this window.
    return true;
}

static void travelByFoot() {
    deferredCalls().clearInput();

    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    MapDestination travelDestination = pOutdoor->getTravelDestination(pParty->pos.x, pParty->pos.y);
    if (!engine->IsUnderwater() && pParty->bFlying || travelDestination.map() == MAP_INVALID) {
        PlayButtonClickSound();
        pParty->pos.x = std::clamp(pParty->pos.x, -maxPartyAxisDistance, maxPartyAxisDistance);
        pParty->pos.y = std::clamp(pParty->pos.y, -maxPartyAxisDistance, maxPartyAxisDistance);
        DialogueEnding();
        current_screen_type = SCREEN_GAME;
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

void GUIWindow_Travel::confirm() {
    travelByFoot(); // Destroys this window.
}

void GUIWindow_Travel::cancel() {
    PlayButtonClickSound();
    pParty->pos.x = std::clamp(pParty->pos.x, -maxPartyAxisDistance, maxPartyAxisDistance);
    pParty->pos.y = std::clamp(pParty->pos.y, -maxPartyAxisDistance, maxPartyAxisDistance);
    DialogueEnding();
    current_screen_type = SCREEN_GAME;
}

static void stayAfterEntryQuestion() {
    back_to_game();
    deferredCalls().clearInput();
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
    current_screen_type = SCREEN_GAME;
}

//----- (00444839) --------------------------------------------------------
GUIWindow_IndoorEntryExit::GUIWindow_IndoorEntryExit(HouseId transitionHouse, unsigned exit_pic_id, const MapDestination &destination, std::string_view locationName,
                                                     EvtContinuation continuation)
    : GUIWindow_Transition(WINDOW_INDOOR_ENTRY_EXIT, SCREEN_INPUT_BLV), _destination(destination), _continuation(continuation) {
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
}

void GUIWindow_IndoorEntryExit::Update() {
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
    GameScreenOverlay::Update();
}

bool GUIWindow_IndoorEntryExit::escape() {
    stayAfterEntryQuestion(); // Destroys this window.
    return true;
}

/**
 * Enters or leaves a place as the question asked, closing the question's window.
 *
 * @param destination                   Where the party goes, or no map to stay.
 * @param continuation                  Event to resume when the party stays.
 */
static void enterOrLeave(MapDestination destination, EvtContinuation continuation) {
    deferredCalls().clearInput();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);

    if (pMovie_Track)
        pMediaPlayer->Unload();
    DialogueEnding(); // Destroys this window.

    bool stayingPut = false;
    if (destination.map() != MAP_INVALID) {
        bool leavingArena = engine->_currentLoadedMapId == MAP_ARENA;
        onMapLeave();
        startMapTransition(destination);
        if (leavingArena)
            pParty->GetPlayingTime() += Duration::fromDays(4);
    } else if (std::optional<PartyPlacement> placement = destination.resolvePlacement()) {
        placeParty(*placement);
    } else {
        stayingPut = true;
    }

    PlayButtonClickSound();
    DialogueEnding();
    back_to_game();
    onEscape();
    if (stayingPut)
        runEvent(continuation.context, continuation.step); // Can open another dialogue, so nothing may run after it.
}

void GUIWindow_IndoorEntryExit::confirm() {
    assert(pDialogueWindow.get() == this);
    enterOrLeave(_destination, _continuation); // Destroys this window.
}

void GUIWindow_IndoorEntryExit::cancel() {
    PlayButtonClickSound();
    pMediaPlayer->Unload();
    DialogueEnding();
    back_to_game();
    onEscape();
}
