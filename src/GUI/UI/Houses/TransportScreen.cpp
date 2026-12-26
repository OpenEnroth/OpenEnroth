#include "TransportScreen.h"

#include <cassert>
#include <optional>
#include <string>
#include <array>
#include <vector>

#include "GUI/UI/GameScreen/StatusBar.h"

#include "Engine/Data/HouseEnumFunctions.h"
#include "Engine/Localization.h"
#include "Engine/PartyPlacement.h"
#include "Engine/SaveLoad.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Color/ColorTable.h"

#include "Utility/IndexedArray.h"

struct TransportInfo {
    MapId uMapInfoID;
    std::array<unsigned char, 7> pSchedule;
    int uTravelTime; // In days.
    Vec3f arrivalPos;
    int arrival_view_yaw;
    QuestBit uQuestBit;  // quest bit required to set for this travel option to be enabled; otherwise 0
};

// 004F09B0
static constexpr std::array<TransportInfo, 35> transportSchedule = {{
//    location name        schedule            days  pos                     yaw   qbit
    { MAP_ERATHIA,         {1, 0, 1, 0, 1, 0, 0}, 2, {-18048,  4636,  833},  1536, QBIT_INVALID },  // for stable
    { MAP_TULAREAN_FOREST, {0, 1, 0, 1, 0, 1, 0}, 2, {-2527,  -6773,  1153}, 896,  QBIT_INVALID },
    { MAP_TATALIA,         {1, 0, 1, 0, 1, 0, 0}, 2, { 4730,  -10580, 320},  1024, QBIT_INVALID },
    { MAP_HARMONDALE,      {0, 1, 0, 1, 0, 1, 0}, 2, {-5692,   11137, 1},    1024, QBIT_INVALID },
    { MAP_DEYJA,           {1, 0, 0, 1, 0, 0, 0}, 3, { 7227,  -16007, 2625}, 640,  QBIT_INVALID },
    { MAP_BRACADA_DESERT,  {0, 0, 1, 0, 0, 1, 0}, 3, { 8923,   17191, 1},    512,  QBIT_INVALID },
    { MAP_AVLEE,           {1, 0, 1, 0, 1, 0, 0}, 3, { 17059,  12331, 512},  1152, QBIT_INVALID },
    { MAP_DEYJA,           {0, 1, 0, 0, 1, 0, 1}, 2, { 7227,  -16007, 2625}, 640,  QBIT_INVALID },
    { MAP_HARMONDALE,      {0, 1, 0, 1, 0, 1, 0}, 2, {-5692,   11137, 1},    1024, QBIT_INVALID },
    { MAP_ERATHIA,         {1, 0, 1, 0, 1, 0, 0}, 3, {-18048,  4636,  833},  1536, QBIT_INVALID },
    { MAP_TULAREAN_FOREST, {0, 1, 0, 1, 0, 1, 0}, 2, {-2527,  -6773,  1153}, 896,  QBIT_INVALID },
    { MAP_ERATHIA,         {1, 0, 1, 0, 1, 0, 1}, 3, {-18048,  4636,  833},  1536, QBIT_INVALID },
    { MAP_HARMONDALE,      {0, 1, 0, 0, 0, 1, 0}, 5, {-5692,   11137, 1},    1024, QBIT_INVALID },
    { MAP_ERATHIA,         {0, 1, 0, 1, 0, 1, 0}, 2, {-18048,  4636,  833},  1536, QBIT_INVALID },
    { MAP_TULAREAN_FOREST, {0, 1, 0, 1, 0, 1, 0}, 3, {-2527,  -6773,  1153}, 896,  QBIT_INVALID },
    { MAP_DEYJA,           {0, 0, 1, 0, 0, 0, 1}, 5, { 7227,  -16007, 2625}, 640,  QBIT_INVALID },
    { MAP_TATALIA,         {0, 1, 0, 1, 0, 1, 0}, 2, {-2183,  -6941,  97},   0,    QBIT_INVALID },
    { MAP_AVLEE,           {1, 0, 0, 0, 1, 0, 0}, 4, { 7913,   9476,  193},  0,    QBIT_INVALID },
    { MAP_EVENMORN_ISLAND, {0, 0, 0, 0, 0, 0, 1}, 7, { 15616,  6390,  193},  1536, QBIT_EVENMORN_MAP_GIVEN },
    { MAP_BRACADA_DESERT,  {0, 0, 1, 0, 0, 0, 0}, 6, { 19171, -19722, 193},  1024, QBIT_INVALID },
    { MAP_AVLEE,           {0, 1, 0, 1, 0, 1, 0}, 3, { 7913,   9476,  193},  0,    QBIT_INVALID },
    { MAP_BRACADA_DESERT,  {1, 0, 1, 0, 0, 0, 0}, 6, { 19171, -19722, 193},  1024, QBIT_INVALID },
    { MAP_TATALIA,         {1, 0, 1, 0, 1, 0, 0}, 4, {-2183,  -6941,  97},   0,    QBIT_INVALID },
    { MAP_TULAREAN_FOREST, {0, 0, 0, 0, 0, 1, 0}, 6, {-709,   -14087, 193},  1024, QBIT_INVALID },  // for boat
    { MAP_ERATHIA,         {0, 0, 0, 0, 0, 0, 1}, 6, {-10471,  13497, 193},  1536, QBIT_INVALID },
    { MAP_EVENMORN_ISLAND, {0, 1, 0, 1, 0, 0, 0}, 1, { 15616,  6390,  193},  1536, QBIT_EVENMORN_MAP_GIVEN },
    { MAP_BRACADA_DESERT,  {0, 1, 0, 1, 0, 0, 0}, 1, { 19171, -19722, 193},  1024, QBIT_INVALID },
    { MAP_ERATHIA,         {0, 1, 0, 1, 0, 1, 0}, 2, {-10471,  13497, 193},  1536, QBIT_INVALID },
    { MAP_BRACADA_DESERT,  {1, 0, 1, 0, 0, 0, 0}, 4, { 19171, -19722, 193},  1024, QBIT_INVALID },
    { MAP_EVENMORN_ISLAND, {0, 0, 0, 0, 0, 0, 1}, 5, { 15616,  6390,  193},  1536, QBIT_EVENMORN_MAP_GIVEN },
    { MAP_AVLEE,           {0, 0, 0, 0, 1, 0, 0}, 5, { 7913,   9476,  193},  0,    QBIT_INVALID },
    { MAP_ERATHIA,         {0, 1, 0, 0, 0, 1, 0}, 4, {-10471,  13497, 193},  1536, QBIT_INVALID },
    { MAP_TULAREAN_FOREST, {1, 0, 1, 0, 1, 0, 0}, 3, {-709,   -14087, 193},  1024, QBIT_INVALID },
    { MAP_TATALIA,         {0, 0, 0, 1, 0, 0, 0}, 5, {-2183,  -6941,  97},   0,    QBIT_INVALID },
    { MAP_ARENA,           {0, 0, 0, 0, 0, 0, 1}, 4, { 3844,   2906,  193},  512,  QBIT_INVALID }
}};

static constexpr IndexedArray<std::array<int, 4>, HOUSE_FIRST_TRANSPORT, HOUSE_LAST_TRANSPORT> transportRoutes = {
    {HOUSE_STABLE_HARMONDALE,       { 0, 1, 1, 34 }},
    {HOUSE_STABLE_ERATHIA,          { 2, 3, 4, 5 }},
    {HOUSE_STABLE_TULAREAN_FOREST,  { 6, 7, 8, 8 }},
    {HOUSE_STABLE_DEYJA,            { 9, 10, 10, 10 }},
    {HOUSE_STABLE_BRACADA_DESERT,   { 11, 11, 12, 12 }},
    {HOUSE_STABLE_TATALIA,          { 13, 13, 13, 13 }},
    {HOUSE_STABLE_AVLEE,            { 14, 14, 15, 15 }},
    {HOUSE_61,                      { 255, 255, 255, 255 }},
    {HOUSE_62,                      { 255, 255, 255, 255 }},
    {HOUSE_BOAT_EMERALD_ISLAND,     { 255, 255, 255, 255 }},
    {HOUSE_BOAT_ERATHIA,            { 16, 17, 18, 19 }},
    {HOUSE_BOAT_TULAREAN_FOREST,    { 18, 20, 21, 21 }},
    {HOUSE_BOAT_BRACADA_DESERT,     { 22, 23, 24, 25 }},
    {HOUSE_BOAT_EVENMORN_ISLAND,    { 22, 22, 23, 23 }},
    {HOUSE_68,                      { 255, 255, 255, 255 }},
    {HOUSE_BOAT_TATALIA,            { 27, 28, 29, 30 }},
    {HOUSE_BOAT_AVLEE,              { 31, 32, 33, 33 }},
    {HOUSE_71,                      { 24, 24, 24, 24 }},
    {HOUSE_72,                      { 255, 255, 255, 255 }},
    {HOUSE_73,                      { 255, 255, 255, 255 }}
};

TransportScreen::TransportScreen(HouseId houseId) : HouseScreen(houseId) {
    _departure.timeout().connect(this, &TransportScreen::depart);
}

std::optional<std::string> TransportScreen::proprietorTopicText(DialogueId topic) const {
    const std::array<int, 4> &routes = transportRoutes[houseId()];
    int slot = std::to_underlying(topic) - std::to_underlying(DIALOGUE_TRANSPORT_SCHEDULE_1);
    if (routes[slot] == 255 || (slot > 0 && routes[slot] == routes[slot - 1]))
        return std::nullopt;

    assert(routes[slot] < transportSchedule.size());
    const TransportInfo &route = transportSchedule[routes[slot]];
    if (!route.pSchedule[pParty->uCurrentDayOfMonth % 7] || (route.uQuestBit != QBIT_INVALID && !pParty->_questBits[route.uQuestBit]))
        return std::nullopt;
    return localization->format(LSTR_D_DAYS_TO_S, getTravelTimeTransportDays(routes[slot]), pMapTable->pInfos[route.uMapInfoID].name);
}

std::optional<HouseNotice> TransportScreen::proprietorNotice(const HousePageWidget &page) const {
    if (page.dialogue() != DIALOGUE_MAIN)
        return std::nullopt;
    if (std::optional<HouseNotice> result = HouseScreen::proprietorNotice(page))
        return result;
    if (!offersTopics(page))
        return HouseNotice(localization->str(LSTR_SORRY_COME_BACK_ANOTHER_DAY), colorTable.White);
    return std::nullopt;
}

TopicResult TransportScreen::payForTrip(DialogueId topic) {
    int pPrice = PriceCalculator::transportCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()]);

    if (pParty->GetGold() < pPrice) {
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
        playHouseSound(houseId(), HOUSE_SOUND_TRANSPORT_NOT_ENOUGH_GOLD);
        return TOPIC_ACTED;
    }

    int choice_id = std::to_underlying(topic) - std::to_underlying(DIALOGUE_TRANSPORT_SCHEDULE_1);
    int routeId = transportRoutes[houseId()][choice_id];
    const TransportInfo *pTravel = &transportSchedule[routeId];

    if (pTravel->pSchedule[pParty->uCurrentDayOfMonth % 7]) {
        if (engine->_currentLoadedMapId != pTravel->uMapInfoID)
            autoSave();

        pParty->TakeGold(pPrice);
        playHouseSound(houseId(), HOUSE_SOUND_TRANSPORT_TRAVEL);

        SpeechId pSpeech;
        if (isBoat(houseId())) {
            pSpeech = SPEECH_TRAVEL_BOAT;
        } else {
            pSpeech = SPEECH_TRAVEL_HORSE;
        }

        pParty->activeCharacter().playReaction(pSpeech);
        openPage(topic);
        _paidRouteId = routeId;
        _departure.startOnce(Duration::fromRealtimeMilliseconds(houseSoundLengthMs(houseId(), HOUSE_SOUND_TRANSPORT_TRAVEL)));
        return TOPIC_OPENED;
    }

    pAudioPlayer->playUISound(SOUND_error);
    return TOPIC_ACTED;
}

void TransportScreen::depart() {
    restAndHeal(Duration::fromDays(getTravelTimeTransportDays(*_paidRouteId)));
    const TransportInfo &route = transportSchedule[*_paidRouteId];
    _paidRouteId.reset();
    if (engine->_currentLoadedMapId != route.uMapInfoID) {
        engine->_pendingTransition = MapDestination(route.uMapInfoID, PartyPlacement(route.arrivalPos, route.arrival_view_yaw, 0, 0));
        engineFlags |= ENGINE_SKIP_NEXT_WORLD_UPDATE;
        uGameState = GAME_STATE_CHANGE_LOCATION;
    } else {
        pCamera3D->_viewYaw = 0;
        pParty->pos = route.arrivalPos;
        pParty->uFallStartZ = pParty->pos.z;
        pParty->_viewPitch = 0;
        pParty->_viewYaw = route.arrival_view_yaw;
    }

    goBackToFirstPage();
    goBack();
}

void TransportScreen::buildPage(HousePageWidget *page) {
    if (page->dialogue() == DIALOGUE_MAIN) {
        page->addText([this] {
            return localization->format(LSTR_TRAVEL_COST_D_GOLD, PriceCalculator::transportCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()]));
        }, colorTable.White);
        addTopics(page, {DIALOGUE_TRANSPORT_SCHEDULE_1, DIALOGUE_TRANSPORT_SCHEDULE_2, DIALOGUE_TRANSPORT_SCHEDULE_3, DIALOGUE_TRANSPORT_SCHEDULE_4},
                  colorTable.PaleCanary, DIALOGUE_OPTIONS_DENSE);
    } else {
        HouseScreen::buildPage(page);
    }
}

TopicResult TransportScreen::houseDialogueOptionSelected(DialogueId option) {
    return payForTrip(option);
}

int TransportScreen::getTravelTimeTransportDays(int schedule_id) const {
    int travel_time = transportSchedule[schedule_id].uTravelTime;
    if (isBoat(houseId())) {
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_SAILOR))
            travel_time -= 2;
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_NAVIGATOR))
            travel_time -= 3;
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_PIRATE))
            travel_time -= 2;
    } else {
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_HORSEMAN))
            travel_time -= 2;
    }
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_EXPLORER))
        travel_time -= 1;
    if (travel_time < 1)
        travel_time = 1;
    return travel_time;
}

bool isTravelAvailable(HouseId houseId) {
    for (int schedule : transportRoutes[houseId])
        if (transportSchedule[schedule].pSchedule[pParty->uCurrentDayOfMonth % 7] &&
            (transportSchedule[schedule].uQuestBit == QBIT_INVALID || pParty->_questBits[transportSchedule[schedule].uQuestBit]))
            return true;
    return false;
}
