#include "Engine/Graphics/Outdoor.h"

#include <cmath>
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/AssetsManager.h"
#include "Engine/GameType.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Graphics/Collisions.h"
#include "Engine/Graphics/DecalBuilder.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/Lighting.h"
#include "Engine/Graphics/LightsStack.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Random/Random.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/PartyPlacement.h"
#include "Engine/PartyStep.h"
#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/TileTable.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/BspRenderer.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/MonsterTable.h"
#include "Engine/Resources/LOD.h"
#include "Engine/SaveLoad.h"
#include "Engine/Seasons.h"
#include "Engine/Data/TileEnumFunctions.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UITransition.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Logger/Logger.h"
#include "Library/LodFormats/LodFormats.h"

#include "Utility/String/Ascii.h"
#include "Utility/Memory/FreeDeleter.h"
#include "Utility/Math/TrigLut.h"
#include "Utility/Exception.h"

OutdoorLocation *pOutdoor = nullptr;

SkyBillboardStruct SkyBillboard;  // skybox planes

static constexpr IndexedArray<std::array<MapId, 4>, MAP_EMERALD_ISLAND, MAP_SHOALS> footTravelDestinations = {
    // from                      north                south                east                 west
    {MAP_EMERALD_ISLAND,        {MAP_INVALID,         MAP_INVALID,         MAP_INVALID,         MAP_INVALID}},
    {MAP_HARMONDALE,            {MAP_TULAREAN_FOREST, MAP_BARROW_DOWNS,    MAP_TULAREAN_FOREST, MAP_ERATHIA}},
    {MAP_ERATHIA,               {MAP_DEYJA,           MAP_BRACADA_DESERT,  MAP_HARMONDALE,      MAP_TATALIA}},
    {MAP_TULAREAN_FOREST,       {MAP_AVLEE,           MAP_HARMONDALE,      MAP_INVALID,         MAP_DEYJA}},
    {MAP_DEYJA,                 {MAP_TULAREAN_FOREST, MAP_ERATHIA,         MAP_TULAREAN_FOREST, MAP_ERATHIA}},
    {MAP_BRACADA_DESERT,        {MAP_ERATHIA,         MAP_INVALID,         MAP_BARROW_DOWNS,    MAP_INVALID}},
    {MAP_CELESTE,               {MAP_INVALID,         MAP_INVALID,         MAP_INVALID,         MAP_INVALID}},
    {MAP_PIT,                   {MAP_INVALID,         MAP_INVALID,         MAP_INVALID,         MAP_INVALID}},
    {MAP_EVENMORN_ISLAND,       {MAP_INVALID,         MAP_INVALID,         MAP_INVALID,         MAP_INVALID}},
    {MAP_MOUNT_NIGHON,          {MAP_INVALID,         MAP_INVALID,         MAP_INVALID,         MAP_INVALID}},
    {MAP_BARROW_DOWNS,          {MAP_HARMONDALE,      MAP_BRACADA_DESERT,  MAP_HARMONDALE,      MAP_BRACADA_DESERT}},
    {MAP_LAND_OF_THE_GIANTS,    {MAP_INVALID,         MAP_INVALID,         MAP_INVALID,         MAP_INVALID}},
    {MAP_TATALIA,               {MAP_INVALID,         MAP_INVALID,         MAP_ERATHIA,         MAP_INVALID}},
    {MAP_AVLEE,                 {MAP_INVALID,         MAP_TULAREAN_FOREST, MAP_TULAREAN_FOREST, MAP_INVALID}},
    {MAP_SHOALS,                {MAP_INVALID,         MAP_INVALID,         MAP_INVALID,         MAP_INVALID}}
};

static constexpr IndexedArray<std::array<int, 4>, MAP_EMERALD_ISLAND, MAP_SHOALS> footTravelTimes = {
    // from                  north south east west
    {MAP_EMERALD_ISLAND,        {0, 0, 0, 0}},
    {MAP_HARMONDALE,            {5, 5, 7, 5}},
    {MAP_ERATHIA,               {5, 5, 5, 5}},
    {MAP_TULAREAN_FOREST,       {5, 5, 0, 5}},
    {MAP_DEYJA,                 {7, 5, 5, 4}},
    {MAP_BRACADA_DESERT,        {5, 0, 5, 0}},
    {MAP_CELESTE,               {0, 0, 0, 0}},
    {MAP_PIT,                   {0, 0, 0, 0}},
    {MAP_EVENMORN_ISLAND,       {0, 0, 0, 0}},
    {MAP_MOUNT_NIGHON,          {0, 0, 0, 0}},
    {MAP_BARROW_DOWNS,          {5, 7, 7, 5}},
    {MAP_LAND_OF_THE_GIANTS,    {0, 0, 0, 0}},
    {MAP_TATALIA,               {0, 0, 5, 0}},
    {MAP_AVLEE,                 {0, 7, 5, 0}},
    {MAP_SHOALS,                {0, 0, 0, 0}},
};

static constexpr IndexedArray<std::array<MapStartPoint, 4>, MAP_EMERALD_ISLAND, MAP_SHOALS> footTravelArrivalPoints = {
    // from                      north                south                east                 west
    {MAP_EMERALD_ISLAND,        {MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY}},
    {MAP_HARMONDALE,            {MAP_START_POINT_SOUTH, MAP_START_POINT_NORTH, MAP_START_POINT_SOUTH, MAP_START_POINT_EAST}},
    {MAP_ERATHIA,               {MAP_START_POINT_SOUTH, MAP_START_POINT_NORTH, MAP_START_POINT_WEST,  MAP_START_POINT_EAST}},
    {MAP_TULAREAN_FOREST,       {MAP_START_POINT_EAST,  MAP_START_POINT_NORTH, MAP_START_POINT_PARTY, MAP_START_POINT_EAST}},
    {MAP_DEYJA,                 {MAP_START_POINT_WEST,  MAP_START_POINT_NORTH, MAP_START_POINT_WEST,  MAP_START_POINT_NORTH}},
    {MAP_BRACADA_DESERT,        {MAP_START_POINT_SOUTH, MAP_START_POINT_PARTY, MAP_START_POINT_WEST,  MAP_START_POINT_PARTY}},
    {MAP_CELESTE,               {MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY}},
    {MAP_PIT,                   {MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY}},
    {MAP_EVENMORN_ISLAND,       {MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY}},
    {MAP_MOUNT_NIGHON,          {MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY}},
    {MAP_BARROW_DOWNS,          {MAP_START_POINT_SOUTH, MAP_START_POINT_EAST,  MAP_START_POINT_SOUTH, MAP_START_POINT_EAST}},
    {MAP_LAND_OF_THE_GIANTS,    {MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY}},
    {MAP_TATALIA,               {MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_WEST,  MAP_START_POINT_PARTY}},
    {MAP_AVLEE,                 {MAP_START_POINT_PARTY, MAP_START_POINT_NORTH, MAP_START_POINT_NORTH, MAP_START_POINT_PARTY}},
    {MAP_SHOALS,                {MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY, MAP_START_POINT_PARTY}},
};

// MM8's map-edge foot-travel table. The adjacency is from community wikis. The day count and the
// arrival corners are unverified conventions:
//   - `kMm8FootTravelDaysUnsourced`: one flat day-count for every MM8 edge crossing.
//   - `kMm8FootTravelArrivalByDirection`: the destination's start point on the OPPOSITE edge from
//     the one the party left by (e.g. leaving a map's east edge arrives at the destination's west
//     start point) - the same shape MM7's own `footTravelArrivalPoints` rows show throughout.
// MM8's "plane of X" maps (85-88) sit inside this IndexedArray's contiguous id range but aren't
// real outdoor maps (see `isMapOutdoor`, `MapEnumFunctions.h`) - every direction is MAP_INVALID for
// them, so they're unreachable by construction even though the array must name them.
inline constexpr int kMm8FootTravelDaysUnsourced = 1;

static constexpr std::array<MapStartPoint, 4> kMm8FootTravelArrivalByDirection = {
    // north      south      east       west   <- edge the party LEFT by
    MAP_START_POINT_SOUTH, MAP_START_POINT_NORTH, MAP_START_POINT_WEST, MAP_START_POINT_EAST,
};

static constexpr IndexedArray<std::array<MapId, 4>, MAP_MM8_DAGGER_WOUND_ISLAND, MAP_MM8_REGNA> footTravelDestinationsMm8 = {
    // from                              north                    south                     east                      west
    {MAP_MM8_DAGGER_WOUND_ISLAND,       {MAP_INVALID,             MAP_INVALID,              MAP_INVALID,              MAP_INVALID}},
    {MAP_MM8_RAVENSHORE,                {MAP_MM8_ALVAR,           MAP_INVALID,              MAP_MM8_SHADOWSPIRE,      MAP_MM8_GARROTE_GORGE}},
    {MAP_MM8_ALVAR,                     {MAP_INVALID,             MAP_MM8_RAVENSHORE,       MAP_MM8_IRONSAND_DESERT,  MAP_MM8_MURMURWOODS}},
    {MAP_MM8_IRONSAND_DESERT,           {MAP_INVALID,             MAP_MM8_SHADOWSPIRE,      MAP_INVALID,              MAP_MM8_ALVAR}},
    {MAP_MM8_GARROTE_GORGE,             {MAP_MM8_MURMURWOODS,     MAP_MM8_RAVAGE_ROAMING,   MAP_MM8_RAVENSHORE,       MAP_INVALID}},
    {MAP_MM8_SHADOWSPIRE,               {MAP_MM8_IRONSAND_DESERT, MAP_INVALID,              MAP_INVALID,              MAP_MM8_RAVENSHORE}},
    {MAP_MM8_MURMURWOODS,               {MAP_INVALID,             MAP_MM8_GARROTE_GORGE,    MAP_MM8_ALVAR,            MAP_INVALID}},
    {MAP_MM8_RAVAGE_ROAMING,            {MAP_MM8_GARROTE_GORGE,   MAP_INVALID,              MAP_INVALID,              MAP_INVALID}},
    {MAP_MM8_PLANE_OF_AIR,              {MAP_INVALID,             MAP_INVALID,              MAP_INVALID,              MAP_INVALID}},
    {MAP_MM8_PLANE_OF_EARTH,            {MAP_INVALID,             MAP_INVALID,              MAP_INVALID,              MAP_INVALID}},
    {MAP_MM8_PLANE_OF_FIRE,             {MAP_INVALID,             MAP_INVALID,              MAP_INVALID,              MAP_INVALID}},
    {MAP_MM8_PLANE_OF_WATER,            {MAP_INVALID,             MAP_INVALID,              MAP_INVALID,              MAP_INVALID}},
    {MAP_MM8_REGNA,                     {MAP_INVALID,             MAP_INVALID,              MAP_INVALID,              MAP_INVALID}},
};

struct FogProbabilityTableEntry {
    unsigned char small_fog_chance;
    unsigned char average_fog_chance;
    unsigned char dense_fog_chance;
    unsigned char unused;
};

static constexpr IndexedArray<FogProbabilityTableEntry, MAP_EMERALD_ISLAND, MAP_SHOALS> fog_probability_table = {
    {MAP_EMERALD_ISLAND,        {20, 10, 5, 0}},
    {MAP_HARMONDALE,            {20, 10, 5, 0}},
    {MAP_ERATHIA,               {20, 10, 5, 0}},
    {MAP_TULAREAN_FOREST,       {20, 10, 5, 0}},
    {MAP_DEYJA,                 {20, 10, 5, 0}},
    {MAP_BRACADA_DESERT,        {10, 5, 0, 0}},
    {MAP_CELESTE,               {0, 0, 0, 0}},
    {MAP_PIT,                   {0, 0, 0, 0}},
    {MAP_EVENMORN_ISLAND,       {20, 30, 50, 0}},
    {MAP_MOUNT_NIGHON,          {30, 20, 10, 0}},
    {MAP_BARROW_DOWNS,          {10, 5, 0, 0}},
    {MAP_LAND_OF_THE_GIANTS,    {20, 10, 5, 0}},
    {MAP_TATALIA,               {20, 10, 5, 0}},
    {MAP_AVLEE,                 {20, 10, 5, 0}},
    {MAP_SHOALS,                {0, 100, 0, 0}}
};

// for future sky textures?
static constexpr std::array<int, 9> skyTexturesIds1 = {{3, 3, 3, 3, 3, 3, 3, 3, 3}};
static constexpr std::array<int, 7> skyTexturesIds2 = {{3, 3, 3, 3, 3, 3, 3}};

//----- (0047A59E) --------------------------------------------------------
void OutdoorLocation::ExecDraw() {
    /*pCamera3D->debug_flags = 0;
    if (viewparams->draw_d3d_outlines)
        pCamera3D->debug_flags |= ODM_RENDER_DRAW_D3D_OUTLINES;*/

    if (pParty->uCurrentMinute != pOutdoor->uLastSunlightUpdateMinute)
        pOutdoor->UpdateSunlightVectors();

    pOutdoor->UpdateFog();
    // pCamera3D->sr_Reset_list_0037C();

    SkyBillboard.CalcSkyFrustumVec(1, 0, 0, 0, 1, 0);  // sky box frustum
    render->DrawOutdoorSky();
    render->DrawOutdoorTerrain();
    render->DrawOutdoorBuildings();

    // TODO(pskelton): consider order of drawing / lighting
    pMobileLightsStack->uNumLightsActive = 0;
    pStationaryLightsStack->uNumLightsActive = 0;
    engine->StackPartyTorchLight();

    // engine->PrepareBloodsplats(); // not used?
    UpdateDiscoveredArea(worldToGrid(pParty->pos));

    uNumBillboardsToDraw = 0;

    PrepareActorsDrawList();

    PrepareDecorationsRenderList_ODM();

    DrawSpriteObjects();
    render->TransformBillboards();

    // temp hack to show snow every third day in winter
    switch (pParty->uCurrentMonth) {
        case 11:
        case 0:
        case 1:
            pWeather->bRenderSnow = (pParty->uCurrentDayOfMonth % 3) == 0;
            break;
        default:
            pWeather->bRenderSnow = false;
            break;
    }
}

//----- (00441CFF) --------------------------------------------------------
void OutdoorLocation::Draw() {
    pOutdoor->ExecDraw();

    engine->DrawParticles();
    // pWeather->Draw(); // Engine::DrawGUI already calls this once a frame, a second call doubles the snow speed.
    trail_particle_generator.UpdateParticles();
}

//----- (00488E23) --------------------------------------------------------
double OutdoorLocation::GetFogDensityByTime() {
    if (pParty->uCurrentHour < 5) { // Night.
        pWeather->bNight = true;
        return 60.0 * 0.016666668;
    } else if (pParty->uCurrentHour >= 5 && pParty->uCurrentHour < 6) { // Dawn.
        pWeather->bNight = false;
        return (60.0 - (double)(60 * pParty->uCurrentHour +
                                pParty->uCurrentMinute - 300)) *
               0.016666668;
    } else if (pParty->uCurrentHour >= 6 && pParty->uCurrentHour < 20) { // Day.
        pWeather->bNight = false;
        return 0.0;
    } else if (pParty->uCurrentHour >= 20 &&
               pParty->uCurrentHour < 21) { // Dusk.
        pWeather->bNight = false;
        return ((double)(pParty->uCurrentHour - 20) * 60.0 +
                (double)(signed int)pParty->uCurrentMinute) *
               0.016666668;
    } else { // Night.
        pWeather->bNight = true;
        return 60.0 * 0.016666668;
    }
}

//----- (00488F5C) --------------------------------------------------------
bool OutdoorLocation::Initialize(std::string_view filename, int days_played,
                                 int respawn_interval_days,
                                 bool *outdoors_was_respawned) {
    decal_builder->Reset(0);
    engine->particle_engine->ResetParticles();

    if (!filename.empty()) {
        Release();

        Load(filename, days_played, respawn_interval_days, outdoors_was_respawned);

        if (isMapUnderwater(engine->_currentLoadedMapId))
            SetUnderwaterFog();

        return true;
    }

    return false;
}

MapDestination OutdoorLocation::getTravelDestination(int partyX, int partyY) {
    int direction;
    MapId currentMap = engine->_currentLoadedMapId;
    MapId destinationMap;

    if (!isMapOutdoor(currentMap))
        return {};

    // Check which side of the map
    if (partyX < -maxPartyAxisDistance) {
        direction = 3; // west
    } else if (partyX > maxPartyAxisDistance) {
        direction = 2; // east
    } else if (partyY < -maxPartyAxisDistance) {
        direction = 1; // south
    } else if (partyY > maxPartyAxisDistance) {
        direction = 0; // north
    } else {
        return {};
    }

    if (currentMap == MAP_AVLEE && direction == 3) {  // to Shoals
        bool wholePartyUnderwaterSuitEquipped = true;
        for (Character &player : pParty->activeCharacters()) {
            if (!player.hasUnderwaterSuitEquipped()) {
                wholePartyUnderwaterSuitEquipped = false;
                break;
            }
        }

        if (wholePartyUnderwaterSuitEquipped) {
            uDefaultTravelTime_ByFoot = 1;
            pParty->uFlags &= ~(PARTY_FLAG_BURNING | PARTY_FLAG_STANDING_ON_WATER | PARTY_FLAG_WATER_DAMAGE);
            return MapDestination(MAP_SHOALS, MAP_START_POINT_EAST);
        }
    } else if (currentMap == MAP_SHOALS && direction == 2) {  // from Shoals
        uDefaultTravelTime_ByFoot = 1;
        pParty->uFlags &= ~(PARTY_FLAG_BURNING | PARTY_FLAG_STANDING_ON_WATER | PARTY_FLAG_WATER_DAMAGE);
        return MapDestination(MAP_AVLEE, MAP_START_POINT_WEST);
    }

    if (currentMap >= MAP_MM8_DAGGER_WOUND_ISLAND && currentMap <= MAP_MM8_REGNA) {
        destinationMap = footTravelDestinationsMm8[currentMap][direction];
        if (destinationMap == MAP_INVALID)
            return {};

        uDefaultTravelTime_ByFoot = kMm8FootTravelDaysUnsourced;
        return MapDestination(destinationMap, kMm8FootTravelArrivalByDirection[direction]);
    }

    destinationMap = footTravelDestinations[currentMap][direction];
    if (destinationMap == MAP_INVALID)
        return {};

    assert(destinationMap <= MAP_SHOALS);

    uDefaultTravelTime_ByFoot = footTravelTimes[currentMap][direction];
    return MapDestination(destinationMap, footTravelArrivalPoints[currentMap][direction]);
}

int OutdoorLocation::footTravelEdgeDirectionTo(MapId fromMap, MapId toMap) {
    if (!isMapOutdoor(fromMap))
        return -1;

    if (fromMap >= MAP_MM8_DAGGER_WOUND_ISLAND && fromMap <= MAP_MM8_REGNA) {
        for (int direction = 0; direction < 4; direction++)
            if (footTravelDestinationsMm8[fromMap][direction] == toMap)
                return direction;
        return -1;
    }

    for (int direction = 0; direction < 4; direction++)
        if (footTravelDestinations[fromMap][direction] == toMap)
            return direction;
    return -1;
}

//----- (004892E6) --------------------------------------------------------
void OutdoorLocation::UpdateSunlightVectors() {
    unsigned int minutes;
    double v8;

    if (pParty->uCurrentHour >= 5 && pParty->uCurrentHour < 21) {
        minutes = pParty->uCurrentMinute + 60 * (pParty->uCurrentHour - 5);

        this->vSunlight.x = std::cos((minutes * M_PI) / 960.0);
        this->vSunlight.y = 0;
        this->vSunlight.z = std::sin((minutes * M_PI) / 960.0);

        if (minutes >= 480) {
            v8 = 960 - minutes;
        } else {
            v8 = minutes;
        }
        this->max_terrain_dimming_level = (int)(20.0 - v8 / 480.0 * 20.0);
        this->uLastSunlightUpdateMinute = pParty->uCurrentMinute;
    }
}

//----- (004893C1) --------------------------------------------------------
void OutdoorLocation::UpdateFog() {
    fFogDensity = GetFogDensityByTime();
}

int OutdoorLocation::getNumFoodRequiredToRestInCurrentPos(const Vec3f &pos) {
    bool is_on_water = false;
    int floor_face_id = -1;
    ODM_GetFloorLevel(pos, &is_on_water, &floor_face_id);
    if (pParty->isAirborne() || floor_face_id != -1 || is_on_water)
        return 2;

    return foodRequiredForTileset(pTerrain.tilesetByPos(pos));
}

//----- (00489487) --------------------------------------------------------
void OutdoorLocation::SetFog() {
    MapId map_id = engine->_currentLoadedMapId;
    if (map_id == MAP_INVALID || map_id == MAP_CELESTE ||
        map_id == MAP_PIT || map_id > MAP_SHOALS)
        return;

    unsigned chance = vrng->random(100);

    if (chance < fog_probability_table[map_id].small_fog_chance) {
        weather.flags |= MAP_WEATHER_FOGGY;
        weather.fogWeakDistance = 4096;
        weather.fogStrongDistance = 8192;
    } else if (chance <
               fog_probability_table[map_id].small_fog_chance +
                   fog_probability_table[map_id].average_fog_chance) {
        weather.fogWeakDistance = 0;
        weather.fogStrongDistance = 4096;
        weather.flags |= MAP_WEATHER_FOGGY;
    } else if (fog_probability_table[map_id].dense_fog_chance &&
               chance <
                   fog_probability_table[map_id].small_fog_chance +
                       fog_probability_table[map_id].average_fog_chance +
                       fog_probability_table[map_id].dense_fog_chance) {
        weather.fogWeakDistance = 0;
        weather.fogStrongDistance = 2048;
        weather.flags |= MAP_WEATHER_FOGGY;
    } else {
        weather.flags &= ~MAP_WEATHER_FOGGY;
    }

    if (isMapUnderwater(map_id))
        SetUnderwaterFog();
}

//----- (0047CDE2) --------------------------------------------------------
void OutdoorLocation::CreateDebugLocation() {
    this->pTerrain.createDebugTerrain();
    // Drop model views before clearing their backing storage.
    this->pBModels.clear();
    this->vertices.clear();
    this->faces.clear();
    this->pSpawnPoints.clear();

    this->pOMAP.fill(0);
    this->pFaceIDLIST.clear();
    this->sky_texture_filename = "plansky1";
    this->sky_texture = assets->getBitmap(this->sky_texture_filename);
}

//----- (0047CF9C) --------------------------------------------------------
void OutdoorLocation::Release() {
    this->sky_texture_filename = "sky043";

    pBModels.clear();
    vertices.clear();
    faces.clear();
    pSpawnPoints.clear();
    pFaceIDLIST.clear();

    // free shader data for outdoor location
    render->ReleaseTerrain();

    assets->evict(std::move(viewparams->location_minimap));
    sky_texture.reset();
}

void OutdoorLocation::Load(std::string_view filename, int days_played, int respawn_interval_days, bool *outdoors_was_respawned) {
    // TODO(captainurist): figure out whether we still need the underwater tint and mist color below.
    //if (engine->IsUnderwater()) {
    //    pPaletteManager->pPalette_tintColor[0] = 0x10;
    //    pPaletteManager->pPalette_tintColor[1] = 0xC2;
    //    pPaletteManager->pPalette_tintColor[2] = 0x99;
    //    pPaletteManager->SetMistColor(37, 143, 92);
    //} else {
    //    pPaletteManager->pPalette_tintColor[0] = 0;
    //    pPaletteManager->pPalette_tintColor[1] = 0;
    //    pPaletteManager->pPalette_tintColor[2] = 0;
    //    if (pPaletteManager->pPalette_mistColor[0] != 128 ||
    //        pPaletteManager->pPalette_mistColor[1] != 128 ||
    //        pPaletteManager->pPalette_mistColor[2] != 128) {
    //        pPaletteManager->SetMistColor(128, 128, 128);
    //        //pPaletteManager->RecalculateAll();
    //    }
    //}

    std::string_view minimap_filename = filename.substr(0, filename.length() - 4);
    viewparams->location_minimap = assets->getIcon(minimap_filename);

    std::string odm_filename = std::string(filename);
    odm_filename.replace(odm_filename.length() - 4, 4, ".odm");

    std::string ddm_filename = fmt::format("{}.ddm", filename.substr(0, filename.length() - 4));

    if (gameType() == GAME_TYPE_MM8) {
        // MM8's outdoor terrain snapshot (`.odm`) has an extra `attributes` field vs MM7's, see
        // `OutdoorLocation_MM8`.
        OutdoorLocation_MM8 location;
        deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(odm_filename)), &location); // read throws.
        reconstruct(location, this);

        // MM8's outdoor delta (.ddm), see OutdoorDelta_MM8. A new game pre-seeds pMapDeltas with an unspawned copy of
        // every map (lastRespawnDay == 0), so the delta is trusted only after one real respawn.
        // A played .ddm can carry trailing bytes past mapNotes that OutdoorDelta_MM8 doesn't model. Fall back to a
        // fresh respawn instead of crashing.
        OutdoorDelta_MM8 delta;
        auto it = pMapDeltas.find(ddm_filename);
        bool usedPersistedDelta = false;
        if (it != pMapDeltas.end()) {
            try {
                deserialize(lod::decodeMaybeCompressed(it->second), &delta, tags::context(location));
                usedPersistedDelta = delta.header.info.lastRespawnDay != 0;
            } catch (const Exception &e) {
                MM_ERROR("Failed to load '{}', respawning location: {}", ddm_filename, e.what());
            }
        }
        if (usedPersistedDelta) {
            *outdoors_was_respawned = false;
        } else {
            deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(ddm_filename)), &delta, tags::context(location));
            *outdoors_was_respawned = true;
        }
        reconstruct(delta, this);

        // Original .ddm files carry a non-zero lastRespawnDay. Set it here too, so a delta written by this engine is trusted on reload.
        if (*outdoors_was_respawned) {
            ddm.lastRespawnDay = days_played;
            ddm.respawnCount++; // One or more on every map the original has visited.
        }
    } else {
        OutdoorLocation_MM7 location;
        deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(odm_filename)), &location); // read throws.
        reconstruct(location, this);

        bool respawnInitial = false; // Perform initial location respawn?
        bool respawnTimed = false; // Perform timed location respawn?
        OutdoorDelta_MM7 delta;
        if (Blob blob = lod::decodeMaybeCompressed(pMapDeltas.at(ddm_filename))) {
            try {
                deserialize(blob, &delta, tags::context(location));

                size_t totalFaces = 0;
                for (BSPModel &model : pBModels)
                    totalFaces += model.faces.size();

                // Level was changed externally and we have a save there? Don't crash, just respawn.
                if (delta.header.totalFacesCount && delta.header.bmodelCount && delta.header.decorationCount &&
                    (delta.header.totalFacesCount != totalFaces || delta.header.bmodelCount != pBModels.size() || delta.header.decorationCount != pLevelDecorations.size()))
                    respawnInitial = true;

                // Entering the level for the 1st time?
                if (delta.header.info.lastRespawnDay == 0)
                    respawnInitial = true;

                if (engineFlags & ENGINE_LOADING_SAVEGAME)
                    respawn_interval_days = 0x1BAF800;

                if (!respawnInitial && days_played - delta.header.info.lastRespawnDay >= respawn_interval_days)
                    respawnTimed = true;
            } catch (const Exception &e) {
                MM_ERROR("Failed to load '{}', respawning location: {}", ddm_filename, e.what());
                respawnInitial = true;
            }
        }

        assert(respawnInitial + respawnTimed <= 1);

        if (respawnInitial) {
            deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(ddm_filename)), &delta, tags::context(location));
            *outdoors_was_respawned = true;
        } else if (respawnTimed) {
            auto header = delta.header;
            auto fullyRevealedCells = delta.fullyRevealedCells;
            auto partiallyRevealedCells = delta.partiallyRevealedCells;
            deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(ddm_filename)), &delta, tags::context(location));
            delta.header = header;
            delta.fullyRevealedCells = fullyRevealedCells;
            delta.partiallyRevealedCells = partiallyRevealedCells;
            *outdoors_was_respawned = true;
        } else {
            *outdoors_was_respawned = false;
        }

        reconstruct(delta, this);

        if (respawnTimed || respawnInitial)
            ddm.lastRespawnDay = days_played;
        if (respawnTimed)
            ddm.respawnCount++;
    }

    // LABEL_150:
    if (gameType() == GAME_TYPE_MM8) {
        // MM8's outdoor maps name no sky texture, and its bitmaps.lod lacks most of the MM7 names cycled below.
        // MM8's world is permanently under a crimson sky, sunsetclouds is the shipped texture matching it.
        weather.skyTextureName = "sunsetclouds";
    } else if (pWeather->bRenderSnow) {  // Ritor1: it's include for snow
        weather.skyTextureName = "sky19";
    } else if (lastVisitTime) {
        if (lastVisitTime.toDays() % 28 != pParty->uCurrentDayOfMonth) {
            int sky_to_use;
            if (vrng->random(100) >= 20) {
                sky_to_use = skyTexturesIds1[vrng->random(9)];
            } else {
                sky_to_use = skyTexturesIds2[vrng->random(7)];
            }
            weather.skyTextureName = fmt::format("plansky{}", sky_to_use);
        }
    } else {
        weather.skyTextureName = "plansky3";
    }

    this->sky_texture = assets->getBitmap(weather.skyTextureName);

    if (engine->config->graphics.SeasonsChange.value())
        pOutdoor->pTerrain.changeSeason(pParty->uCurrentMonth);
}

//----- (0047EF60) --------------------------------------------------------
int OutdoorLocation::UpdateDiscoveredArea(Vec2i gridPos) {
    for (int i = -10; i < 10; i++) {
        int currYpos = gridPos.y + i - 20;
        for (int j = -10; j < 10; j++) {
            int currXpos = gridPos.x + j - 20;
            int distanceSquared = i * i + j * j;
            if (distanceSquared <= 100 && currYpos >= 0 && currYpos <= 87 && currXpos >= 0 && currXpos <= 87) {
                unsigned char v13 = 1 << (7 - currXpos % 8);
                this->uPartiallyRevealedCellOnMap[currYpos][currXpos / 8] |= v13;
                if (distanceSquared <= 49)
                    this->uFullyRevealedCellOnMap[currYpos][currXpos / 8] |= v13;
            }
        }
    }
    return 1;
}

//----- (0047F04C) --------------------------------------------------------
bool OutdoorLocation::IsMapCellFullyRevealed(int x_pos, int y_pos) {
    if (x_pos < 0 || x_pos >= 88 || y_pos < 0 || y_pos >= 88) {
        return false;
    } else {
        return (uFullyRevealedCellOnMap[y_pos][x_pos / 8] & (1 << (7 - (x_pos) % 8))) != 0;
    }
}

//----- (0047F097) --------------------------------------------------------
bool OutdoorLocation::IsMapCellPartiallyRevealed(int x_pos, int y_pos) {
    if (x_pos < 0 || x_pos >= 88 || y_pos < 0 || y_pos >= 88) {
        return false;
    } else {
        return (uPartiallyRevealedCellOnMap[y_pos][x_pos / 8] & (1 << (7 - (x_pos) % 8))) != 0;
    }
}

//----- (0047F138) --------------------------------------------------------
bool OutdoorLocation::PrepareDecorations() {
    int v1 = 0;

    decorationsWithSound.clear();
    for (unsigned i = 0; i < pLevelDecorations.size(); ++i) {
        LevelDecoration *decor = &pLevelDecorations[i];

        const DecorationData *decoration = pDecorationTable->decoration(decor->uDecorationDescID);

        if (decoration->uSoundID != SOUND_Invalid)
            decorationsWithSound.push_back(i);

        if ((engine->_currentLoadedMapId == MAP_EVENMORN_ISLAND) && decor->uCog == 20)
            decor->uFlags |= LEVEL_DECORATION_OBELISK_CHEST;
        if (!decor->uEventID) {
            if (decor->IsInteractive()) {
                if (v1 < 124) {
                    decor->eventVarId = v1;
                    if (!engine->_persistentVariables.decorVars[v1++])
                        decor->uFlags |= LEVEL_DECORATION_INVISIBLE;
                }
            }
        }
    }

    pGameLoadingUI_ProgressBar->Progress();
    return true;
}

//----- (0047F2D3) --------------------------------------------------------
bool OutdoorLocation::InitalizeActors(MapId a1) {
    bool alert_status;

    alert_status = false;
    for (Actor &actor : pActors) {
        if (!(actor.attributes & ACTOR_UNKNOW7)) {
            if (!alert_status) {
                actor.currentActionTime = 0_ticks;
                actor.currentActionLength = 0_ticks;
                if (actor.attributes & ACTOR_UNKNOW11)
                    actor.aiState = AIState::Disabled;
                if (actor.aiState != AIState::Removed &&
                    actor.aiState != AIState::Disabled &&
                    (actor.hp == 0 ||
                     actor.monsterInfo.hp == 0))
                    actor.aiState = AIState::Dead;
                actor.velocity.x = 0;
                actor.velocity.y = 0;
                actor.velocity.z = 0;
                actor.UpdateAnimation();
                actor.monsterInfo.hostilityType =
                    HOSTILITY_FRIENDLY;
                actor.PrepareSprites(0);
            } else {
                actor.aiState = AIState::Disabled;
                actor.attributes |= ACTOR_UNKNOW11;
            }
        } else if (a1 == MAP_INVALID) {
            actor.aiState = AIState::Disabled;
            actor.attributes |= ACTOR_UNKNOW11;
        } else if (alert_status) {
            actor.currentActionTime = 0_ticks;
            actor.currentActionLength = 0_ticks;
            if (actor.attributes & ACTOR_UNKNOW11)
                actor.aiState = AIState::Disabled;
            if (actor.aiState != AIState::Removed &&
                actor.aiState != AIState::Disabled &&
                (actor.hp == 0 ||
                 actor.monsterInfo.hp == 0))
                actor.aiState = AIState::Dead;
            actor.velocity.x = 0;
            actor.velocity.y = 0;
            actor.velocity.z = 0;
            actor.UpdateAnimation();
            actor.monsterInfo.hostilityType =
                HOSTILITY_FRIENDLY;
            actor.PrepareSprites(0);
        } else {
            actor.aiState = AIState::Disabled;
            actor.attributes |= ACTOR_UNKNOW11;
            alert_status = GetAlertStatus();
        }
    }

    pGameLoadingUI_ProgressBar->Progress();
    return 1;
}

// TODO: move to actors?
//  combined with IndoorLocation::PrepareActorRenderList_BLV() (0043FDED) ----
//----- (0047B42C) --------------------------------------------------------
void OutdoorLocation::PrepareActorsDrawList() {
    unsigned int Angle_To_Cam;
    Duration Cur_Action_Time;
    SpriteFrame *frame;
    int Sprite_Octant;

    for (int i = 0; i < pActors.size(); ++i) {
        pActors[i].attributes &= ~ACTOR_VISIBLE;
        if (pActors[i].aiState == Removed || pActors[i].aiState == Disabled)
            continue;

        if (uNumBillboardsToDraw >= pBillboardRenderList.size()) {
            MM_WARNING("Billboards Full");
            return;
        }

        // view culling
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            bool onlist = false;
            for (unsigned j = 0; j < pBspRenderer->uNumVisibleNotEmptySectors; j++) {
                if (pBspRenderer->pVisibleSectorIDs_toDrawDecorsActorsEtcFrom[j] == pActors[i].sectorId) {
                    onlist = true;
                    break;
                }
            }
            if (!onlist) continue;
        } else {
            if (!IsCylinderInFrustum(pActors[i].pos, pActors[i].radius)) continue;
        }

        Angle_To_Cam = TrigLUT.atan2(pActors[i].pos.x - pCamera3D->vCameraPos.x, pActors[i].pos.y - pCamera3D->vCameraPos.y);
        Sprite_Octant = ((signed int)(TrigLUT.uIntegerPi +
                                      ((signed int)TrigLUT.uIntegerPi >> 3) + pActors[i].yawAngle -
                                      Angle_To_Cam) >> 8) & 7;

        Cur_Action_Time = pActors[i].currentActionTime;
        if (pParty->bTurnBasedModeOn) {
            if (pActors[i].currentActionAnimation == ANIM_Walking)
                Cur_Action_Time = i * 32_ticks + animTimer->time();
        } else {
            if (pActors[i].currentActionAnimation == ANIM_Walking)
                Cur_Action_Time = i * 32_ticks + gameTimer->time();
        }

        if (pActors[i].buffs[ACTOR_BUFF_STONED].Active() ||
            pActors[i].buffs[ACTOR_BUFF_PARALYZED].Active())
            Cur_Action_Time = 0_ticks;

        Vec3f posMod = pActors[i].pos;
        int v49 = 0;
        float v4 = 0.0f;
        if (pActors[i].aiState == Materializing) {
            if (pActors[i].summonerId.type() != OBJECT_Actor ||
                pActors[pActors[i].summonerId.id()]
                .monsterInfo.specialAbilityDamageDiceSides != 1) {
                posMod.z += floorf(pActors[i].height * 0.5f + 0.5f);
            } else {
                v49 = 1;
                spell_fx_renderer->_4A7F74(pActors[i].pos.x, pActors[i].pos.y, posMod.z);
                v4 = (1.0 - (double)pActors[i].currentActionTime.ticks() /
                            (double)pActors[i].currentActionLength.ticks()) *
                     (double)(2 * pActors[i].height);
                posMod.z -= floorf(v4 + 0.5f);
                if (posMod.z > pActors[i].pos.z) posMod.z = pActors[i].pos.z;
            }
        }


        if (pActors[i].aiState == Materializing && !v49) {
            frame = pSpriteFrameTable->GetFrame(uSpriteID_Spell11, Cur_Action_Time);
        } else if (pActors[i].aiState == Rising) {
            frame = pSpriteFrameTable->GetFrameReversed(pActors[i].spriteIds[pActors[i].currentActionAnimation], Cur_Action_Time);
        } else {
            frame = pSpriteFrameTable->GetFrame(
                pActors[i].spriteIds[pActors[i].currentActionAnimation], Cur_Action_Time);
        }

        // no sprite frame to draw
        if (frame->spriteName == "null") continue;


        if (frame->glowRadius) {
            pMobileLightsStack->AddLight(posMod, pActors[i].sectorId, frame->glowRadius, colorTable.White,
                                         _4E94D3_light_type);
        }

        BillboardFlags flags = billboardFlagsForSprite(frame->flags, Sprite_Octant);
        if (pActors[i].buffs[ACTOR_BUFF_STONED].Active())
            flags |= BILLBOARD_STONED;

        Vec2f billScale = { frame->scale, frame->scale };
        if (pActors[i].buffs[ACTOR_BUFF_SHRINK].Active() && pActors[i].buffs[ACTOR_BUFF_SHRINK].power > 0) {
            billScale.y /= pActors[i].buffs[ACTOR_BUFF_SHRINK].power;
        } else if (pActors[i].massDistortionTime) {
            billScale.y *= spell_fx_renderer->_4A806F_get_mass_distortion_value(&pActors[i]);
        }

        if (render->AddBillboardIfVisible(frame->sprites[Sprite_Octant], frame->paletteId, posMod, billScale, flags, Pid(OBJECT_Actor, i), pActors[i].sectorId)) {
            pActors[i].attributes |= ACTOR_VISIBLE;
            // TODO(pskelton): drop tint color anyway?
            pBillboardRenderList[uNumBillboardsToDraw - 1].sTintColor = pMonsterTable->monsters[pActors[i].monsterInfo.id].tintColor;
        }
    }
}

// TODO(pskelton): clean up
void OutdoorLocation::PrepareDecorationsRenderList_ODM() {
    Duration v6;
    int v7;
    SpriteFrame *frame;
    int v13;
    Color color;
    BillboardFlags v38;

    for (unsigned int i = 0; i < pLevelDecorations.size(); ++i) {
        if (uNumBillboardsToDraw >= pBillboardRenderList.size()) {
            MM_WARNING("Billboards Full");
            return;
        }

        // view cull
        if (!IsCylinderInFrustum(pLevelDecorations[i].vPosition, 512.0f)) continue;

        // LevelDecoration *decor = &pLevelDecorations[i];
        if ((!(pLevelDecorations[i].uFlags & LEVEL_DECORATION_OBELISK_CHEST) ||
            pLevelDecorations[i].IsObeliskChestActive()) &&
            !(pLevelDecorations[i].uFlags & LEVEL_DECORATION_INVISIBLE)) {
            const DecorationData *decor_desc = pDecorationTable->decoration(pLevelDecorations[i].uDecorationDescID);
            if (!(decor_desc->uFlags & DECORATION_DATA_EMITS_FIRE)) {
                if (!(decor_desc->uFlags & (DECORATION_DATA_MARKER | DECORATION_DATA_DONT_DRAW))) {
                    v6 = animTimer->time();
                    v7 = std::abs(pLevelDecorations[i].vPosition.x +
                        pLevelDecorations[i].vPosition.y);

                    frame = pSpriteFrameTable->GetFrame(decor_desc->uSpriteID,
                        v6 + Duration::fromTicks(v7));

                    if (engine->config->graphics.SeasonsChange.value())
                        frame = LevelDecorationChangeSeason(decor_desc, v6 + Duration::fromTicks(v7), pParty->uCurrentMonth);

                    if (!frame || frame->textureName == "null" || frame->sprites[0] == NULL)
                        continue;

                    // v8 = pSpriteFrameTable->GetFrame(decor_desc->uSpriteID,
                    // v6 + v7);

                    int v10 = TrigLUT.atan2(pLevelDecorations[i].vPosition.x - pCamera3D->vCameraPos.x,
                                            pLevelDecorations[i].vPosition.y - pCamera3D->vCameraPos.y);
                    v13 = ((signed int)(TrigLUT.uIntegerPi +
                        ((signed int)TrigLUT.uIntegerPi >>
                            3) +
                        pLevelDecorations[i]._yawAngle -
                        (int64_t)v10) >>
                        8) &
                        7;
                    int v37 = v13;


                    if (engine->config->graphics.AddMoreLights.value()) {
                        // This is an attempt to make the game look more nice.
                        // In MM7 data some sprites like a "cauldron" do not emit light.
                        // In MM8 pedestals and campfires have large radius and bright color (too bright actually).
                        // The following changes makes OpenEnroth look more like MM8.
                        // OpenEnroth do not support mods and data patches right now. TODO(pskelton): data patch
                        // So the changes are in C++ code. But it better be placed in lua scripts or binary data patches.
                        static const std::unordered_set<DecorationId> lightEmittingDecorations = {
                            DECORATION_CAMPFIRE_5, DECORATION_CAULDRON_6, DECORATION_BARREL_27, DECORATION_BURNED_OUT_FIRE_222, DECORATION_FIRE_184, DECORATION_MUSHROOM_187,
                            DECORATION_MUSHROOM_190, DECORATION_BEACON_FIRE_206, DECORATION_BEACON_FIRE_207, DECORATION_BEACON_FIRE_208, DECORATION_BEACON_FIRE_209,
                            DECORATION_MAGIC_PEDASTAL_210, DECORATION_MAGIC_PEDASTAL_211, DECORATION_MAGIC_PEDASTAL_212, DECORATION_MAGIC_PEDASTAL_213, DECORATION_MAGIC_PEDASTAL_214,
                            DECORATION_MAGIC_PEDASTAL_215, DECORATION_MAGIC_PEDASTAL_216, DECORATION_MAGIC_PEDASTAL_217, DECORATION_MAGIC_PEDASTAL_218, DECORATION_MAGIC_PEDASTAL_219,
                            DECORATION_MAGIC_PEDASTAL_220, DECORATION_MAGIC_PEDASTAL_221
                        };

                        if (lightEmittingDecorations.contains(pLevelDecorations[i].uDecorationDescID))
                             frame->glowRadius = engine->config->graphics.DefaultLightRadius.value();
                    }

                    Color defaultLightColor = engine->config->graphics.DefaultLightColor.value();
                    if (frame->glowRadius) {
                        color = defaultLightColor;
                        if (render->config->graphics.ColoredLights.value()) {
                            color = decor_desc->uColoredLight;
                            // to avoid black lights
                            if (color == Color(0, 0, 0))
                                color = defaultLightColor;
                        }
                        Vec3f lightPos = pLevelDecorations[i].vPosition + Vec3f(0, 0, decor_desc->uDecorationHeight / 2);
                        pStationaryLightsStack->AddLight(lightPos, 0, frame->glowRadius, color, _4E94D0_light_type);
                    }


                    render->AddBillboardIfVisible(frame->sprites[(int64_t)v37], frame->paletteId, pLevelDecorations[i].vPosition, { frame->scale, frame->scale },
                        v38, Pid(OBJECT_Decoration, i));
                }
            } else {
                spell_fx_renderer->addFireParticle(pLevelDecorations[i].vPosition);
            }
        }
    }
}

// TODO: Move this to sprites ?
// combined with IndoorLocation::PrepareItemsRenderList_BLV() (0044028F)
void OutdoorLocation::DrawSpriteObjects() {
    for (unsigned int i = 0; i < pSpriteObjects.size(); ++i) {
        // exit if we are at max sprites
        if (uNumBillboardsToDraw >= pBillboardRenderList.size()) {
            MM_WARNING("Billboards Full");
            break;
        }

        SpriteObject *object = &pSpriteObjects[i];
        if (!object->uObjectDescID)  // item probably pciked up - this also gets wiped at end of sprite anims/ particle effects
            continue;
        if (!object->HasSprite())
            continue;

        // view culling
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            bool onlist = false;
            for (unsigned j = 0; j < pBspRenderer->uNumVisibleNotEmptySectors; j++) {
                if (pBspRenderer->pVisibleSectorIDs_toDrawDecorsActorsEtcFrom[j] == object->uSectorID) {
                    onlist = true;
                    break;
                }
            }
            if (!onlist) continue;
        } else {
            if (!IsCylinderInFrustum(object->vPosition, 512.0f)) continue;
        }

        // render as sprte 500 - 9081
        if (spell_fx_renderer->RenderAsSprite(object) ||
            ((object->spriteId < SPRITE_SPELL_FIRE_TORCH_LIGHT || object->spriteId >= SPRITE_10000) && // Not a spell sprite.
             (object->spriteId < SPRITE_PROJECTILE_AIR_BOLT || object->spriteId >= SPRITE_OBJECT_EXPLODE) && // Not a projectile.
             (object->spriteId < SPRITE_TRAP_FIRE || object->spriteId > SPRITE_TRAP_BODY))) { // Not a trap.
            SpriteFrame *frame = object->spriteFrame();
            if (frame->spriteName == "null" || frame->textureName == "null") {
                MM_TRACE("Trying to draw sprite with null frame");
                continue;
            }

            // sprite angle to camera
            unsigned int angle = TrigLUT.atan2(object->vPosition.x - pCamera3D->vCameraPos.x, object->vPosition.y - pCamera3D->vCameraPos.y);
            int octant = ((TrigLUT.uIntegerPi + (TrigLUT.uIntegerPi >> 3) + object->uFacing - angle) >> 8) & 7;

            if (!frame->sprites[octant]) {
                MM_TRACE("Trying to draw sprite with missing octant texture");
                continue;
            }

            Vec3f posMod = object->vPosition;
            // centre sprite
            if (frame->flags & SPRITE_FRAME_CENTER)
                posMod.z -= (frame->scale * frame->sprites[octant]->height()) / 2;

            BillboardFlags setflags = billboardFlagsForSprite(frame->flags, octant);

            // lighting
            int lightradius = frame->glowRadius * object->field_22_glow_radius_multiplier;

            Color color = pSpriteObjects[i].GetParticleTrailColor();
            if (color.r == 0) color.r = 0xFF;
            if (color.g == 0) color.g = 0xFF;
            if (color.b == 0) color.b = 0xFF;
            if (lightradius) {
                pMobileLightsStack->AddLight(object->vPosition,
                                             object->uSectorID, lightradius, color, _4E94D3_light_type);
            }

            if (render->AddBillboardIfVisible(frame->sprites[octant], frame->paletteId, posMod, { frame->scale, frame->scale }, setflags, Pid(OBJECT_Sprite, i), object->uSectorID))
                object->uAttributes |= SPRITE_VISIBLE;
        }
    }
}

float ODM_GetFloorLevel(const Vec3f &pos, bool *pIsOnWater, int *faceId) {
    std::array<int, 20> current_Face_id{};                   // dword_721110
    std::array<float, 20> odm_floor_level{};
    current_Face_id[0] = -1;
    odm_floor_level[0] = pOutdoor->pTerrain.heightByPos(pos);
    *pIsOnWater = pOutdoor->pTerrain.isWaterByPos(pos);

    int surface_count = 1;

    for (BSPModel &model : pOutdoor->pBModels) {
        if (!model.boundingBox.containsXY(pos.x, pos.y))
            continue;

        if (model.faces.empty())
            continue;

        for (int faceId : model.faces) {
            BLVFace &face = pOutdoor->faces[faceId];
            if (face.Ethereal())
                continue;

            if (face.vertexIds.empty())
                continue;

            if (face.polygonType != POLYGON_Floor && face.polygonType != POLYGON_InBetweenFloorAndWall)
                continue;

            if (!face.boundingBox.containsXY(pos.x, pos.y))
                continue;

            int slack = engine->config->debug.FloorChecksEps.value();
            if (!face.Contains(pos, model.index, slack, FACE_XY_PLANE))
                continue;

            int floor_level;
            if (face.polygonType == POLYGON_Floor) {
                floor_level = pOutdoor->vertices[face.vertexIds[0]].z;
            } else {
                floor_level = face.zCalc.calculate(pos.x, pos.y);
            }
            odm_floor_level[surface_count] = floor_level;
            current_Face_id[surface_count] = face.faceId;
            surface_count++;

            if (surface_count >= 20)
                break;
        }

        if (surface_count >= 20)
            break; // The break above only exits the face loop, without this one the next model overruns the arrays.
    }

    if (surface_count == 1) {
        *faceId = -1;
        return odm_floor_level[0]; // No bmodels, just the terrain.
    }

    float current_floor_level = odm_floor_level[0];
    int current_idx = 0;
    for (unsigned i = 1; i < surface_count; ++i) {
        if (current_floor_level <= pos.z + 5) {
            if (odm_floor_level[i] >= current_floor_level && odm_floor_level[i] <= pos.z + 5) {
                current_floor_level = odm_floor_level[i];
                current_idx = i;
            }
        } else if (odm_floor_level[i] < current_floor_level) {
            current_floor_level = odm_floor_level[i];
            current_idx = i;
        }
    }
    *faceId = current_Face_id[current_idx];

    if (current_idx)
        *pIsOnWater = pOutdoor->faces[current_Face_id[current_idx]].isFluid();

    return std::max(odm_floor_level[0], odm_floor_level[current_idx]);
}

//----- (0046BE0A) --------------------------------------------------------
void ODM_UpdateUserInputAndOther() {
    ODM_ProcessPartyActions();

    if (pParty->pos.x < -maxPartyAxisDistance || pParty->pos.x > maxPartyAxisDistance ||
        pParty->pos.y < -maxPartyAxisDistance || pParty->pos.y > maxPartyAxisDistance) {
        MapDestination destination = pOutdoor->getTravelDestination(pParty->pos.x, pParty->pos.y);
        if (!engine->IsUnderwater() && (pParty->isAirborne() || (pParty->uFlags & (PARTY_FLAG_STANDING_ON_WATER | PARTY_FLAG_WATER_DAMAGE)) ||
                             pParty->uFlags & PARTY_FLAG_BURNING || pParty->bFlying) || destination.map() == MAP_INVALID) {
            pParty->pos.x = std::clamp(pParty->pos.x, -maxPartyAxisDistance, maxPartyAxisDistance);
            pParty->pos.y = std::clamp(pParty->pos.y, -maxPartyAxisDistance, maxPartyAxisDistance);
        } else {
            pDialogueWindow = std::make_unique<GUIWindow_Travel>();  // TravelUI_Load();
        }
    }

    UpdateActors_ODM();
}
//----- (0041F54A) --------------------------------------------------------
void OutdoorLocation::LoadActualSkyFrame() {
    assets->evict(std::move(rest_ui_sky_frame_current));

    // The sky-frame names differ per game - MM7's icons.lod pads the index to three
    // digits ("terra099"), MM8's to four ("terra0091", 244 frames terra0000..terra0243).
    int skyFrameIndex = pParty->uCurrentMinute / 6 + 10 * pParty->uCurrentHour;
    rest_ui_sky_frame_current = gameType() == GAME_TYPE_MM8 ? assets->getImage_ColorKey(fmt::format("TERRA{:04}", skyFrameIndex))
                                                            : assets->getIcon(fmt::format("TERRA{:03}", skyFrameIndex));
}

OutdoorLocation::OutdoorLocation() {
    this->decal_builder = EngineIocContainer::ResolveDecalBuilder();
    this->spell_fx_renderer = EngineIocContainer::ResolveSpellFxRenderer();

    uLastSunlightUpdateMinute = 0;

    engine->config->graphics.SeasonsChange.addListener(this, [this](bool seasonsChange) {
        pTerrain.changeSeason(seasonsChange ? pParty->uCurrentMonth : 6);
        render->ReleaseTerrain();
    });
}

OutdoorLocation::~OutdoorLocation() {
    engine->config->graphics.SeasonsChange.removeListeners(this);
}

// TODO(pskelton): Magic numbers
// TODO(pskelton): Split function up
// TODO(pskelton): Pass party as param
//----- (00473893) --------------------------------------------------------
void ODM_ProcessPartyActions() {
    bool waterWalkActive = false;
    pParty->uFlags &= ~PARTY_FLAG_STANDING_ON_WATER;
    if (pParty->WaterWalkActive()) {
        waterWalkActive = true;
        if (!pParty->pPartyBuffs[PARTY_BUFF_WATER_WALK].isGM &&
            pParty->pCharacters[pParty->pPartyBuffs[PARTY_BUFF_WATER_WALK].caster].mana <= 0)
            waterWalkActive = false;
    }
    if (pParty->LevitateActive())
        waterWalkActive = true; // hovers over water like Water Walk, and the mana drain keys off the Water Walk buff alone

    int floorFaceId = -1;
    bool partyIsOnWater = false;

    float floorZ = ODM_GetFloorLevel(pParty->pos, &partyIsOnWater, &floorFaceId);
    bool partyNotOnModel = floorFaceId == -1;
    int currentGroundLevel = floorZ + 1;

    bool partyHasFeatherFall = pParty->FeatherFallActive() || pParty->wearsItem(ITEM_ARTIFACT_LADYS_ESCORT)
                                    || pParty->uFlags & (PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING);
    if (partyHasFeatherFall) {
        pParty->uFallStartZ = floorZ;
    } else {
        floorZ = pParty->uFallStartZ;
    }

    // face id of any model ceiling face above party
    int ceilingFaceID = 0;
    // height of any model ceiling above party
    int ceilingHeight = -1;

    if (pParty->bFlying)
        ceilingHeight = GetCeilingHeight(pParty->pos.x, pParty->pos.y, pParty->pos.z + pParty->height, &ceilingFaceID);

    // is the party in the air - NB not accurate when on slopes of models
    bool partyNotTouchingFloor = false;
    if (pParty->pos.z <= currentGroundLevel) {  // landing from flight
        ceilingHeight = -1;
        pParty->bFlying = false;
        pParty->uFlags &= ~(PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING);
    } else {
        partyNotTouchingFloor = true;
    }

    bool partyCloseToGround = pParty->pos.z - currentGroundLevel <= 32;

    // check if we should be flying
    if (!engine->IsUnderwater() && !pParty->FlyActive()) {
        pParty->bFlying = false;
        pParty->uFlags &= ~PARTY_FLAG_LANDING;
    }

     // is party standing on any trigger faces
    int triggerID = 0;
    Pid triggerPid;
    if (!partyNotTouchingFloor) {
        if (pParty->floor_face_id != floorFaceId && floorFaceId != -1) {
            const BLVFace &face = pOutdoor->faces[floorFaceId];
            if (face.attributes & FACE_PRESSURE_PLATE && !pParty->LevitateActive()) {
                triggerID = face.eventId;
                triggerPid = Pid::face(floorFaceId);
            }
        }
        pParty->floor_face_id = floorFaceId;
    }

    // set params before input
    Vec3f partyInputSpeed = Vec3f(0, 0, pParty->velocity.z);
    if (pParty->bFlying)
        partyInputSpeed.z = 0;
    int partyOldFlightZ = pParty->sPartySavedFlightZ;

    bool partyAtHighSlope = pOutdoor->pTerrain.isSlopeTooHighByPos(pParty->pos);
    bool partyIsRunning = false;
    bool partyIsWalking = false;
    bool noFlightBob = false;

    bool flyDown = false;

    // TODO(captainurist): #time think about a better way to write this formula.
    int64_t dturn = gameTimer->dt().ticks() * pParty->_yawRotationSpeed * TrigLUT.uIntegerPi / 180 / Duration::TICKS_PER_REALTIME_SECOND;
    while (pPartyActionQueue->uNumActions) {
        switch (pPartyActionQueue->Next()) {
            case PARTY_FlyUp:
            {
                if (!pParty->FlyActive() && !engine->IsUnderwater()) break;

                pParty->bFlying = false;
                if (engine->IsUnderwater() ||
                    pParty->pPartyBuffs[PARTY_BUFF_FLY].isGM ||
                    (pParty->pCharacters[pParty->pPartyBuffs[PARTY_BUFF_FLY].caster].mana > 0 || engine->config->debug.AllMagic.value())) {
                    if (pParty->sPartySavedFlightZ < engine->config->gameplay.MaxFlightHeight.value() || partyNotTouchingFloor) {
                        pParty->bFlying = true;
                        pParty->velocity.z = 0;
                        noFlightBob = true;
                        pParty->uFlags &= ~(PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING);
                        if (pParty->sPartySavedFlightZ < engine->config->gameplay.MaxFlightHeight.value()) {
                            partyInputSpeed.z = pParty->walkSpeed * 4;
                            partyOldFlightZ = pParty->pos.z;
                        }
                    }
                }
            } break;

            case PARTY_FlyDown:
                // Fly down behaviour is now handled below with landing
                flyDown = true;
                break;

            case PARTY_TurnLeft:
                if (engine->config->settings.TurnSpeed.value() > 0) {
                    pParty->_viewYaw += engine->config->settings.TurnSpeed.value();  // discrete turn
                } else {
                    pParty->_viewYaw += dturn * fTurnSpeedMultiplier;  // time-based smooth turn
                }

                pParty->_viewYaw &= TrigLUT.uDoublePiMask;
                break;

            case PARTY_TurnRight:
                if (engine->config->settings.TurnSpeed.value() > 0) {
                    pParty->_viewYaw -= engine->config->settings.TurnSpeed.value();
                } else {
                    pParty->_viewYaw -= dturn * fTurnSpeedMultiplier;
                }

                pParty->_viewYaw &= TrigLUT.uDoublePiMask;
                break;

            case PARTY_FastTurnLeft:
                if (engine->config->settings.TurnSpeed.value() > 0) {
                    pParty->_viewYaw += engine->config->settings.TurnSpeed.value();
                } else {
                    pParty->_viewYaw += 2.0f * fTurnSpeedMultiplier * dturn;
                }

                pParty->_viewYaw &= TrigLUT.uDoublePiMask;
                break;

            case PARTY_FastTurnRight:
                if (engine->config->settings.TurnSpeed.value() > 0) {
                    pParty->_viewYaw -= engine->config->settings.TurnSpeed.value();
                } else {
                    pParty->_viewYaw -= 2.0f * fTurnSpeedMultiplier * dturn;
                }

                pParty->_viewYaw &= TrigLUT.uDoublePiMask;
                break;

            case PARTY_StrafeLeft:
            {
                float sin_y = sinf(2 * M_PI * pParty->_viewYaw / 2048.0);
                float dx = sin_y * pParty->walkSpeed * fWalkSpeedMultiplier;
                partyInputSpeed.x -= 3 * dx / 4;

                float cos_y = cosf(2 * M_PI * pParty->_viewYaw / 2048.0);
                float dy = cos_y * pParty->walkSpeed * fWalkSpeedMultiplier;
                partyInputSpeed.y += 3 * dy / 4;

                partyIsWalking = true;
            } break;

            case PARTY_StrafeRight:
            {
                float sin_y = sinf(2 * M_PI * pParty->_viewYaw / 2048.0);
                float dx = sin_y * pParty->walkSpeed * fWalkSpeedMultiplier;
                partyInputSpeed.x += 3 * dx / 4;

                float cos_y = cosf(2 * M_PI * pParty->_viewYaw / 2048.0);
                float dy = cos_y * pParty->walkSpeed * fWalkSpeedMultiplier;
                partyInputSpeed.y -= 3 * dy / 4;

                partyIsWalking = true;
            } break;

            case PARTY_WalkForward:
            {
                float sin_y = sinf(2 * M_PI * pParty->_viewYaw / 2048.0),
                      cos_y = cosf(2 * M_PI * pParty->_viewYaw / 2048.0);

                float dx = cos_y * pParty->walkSpeed * fWalkSpeedMultiplier;
                float dy = sin_y * pParty->walkSpeed * fWalkSpeedMultiplier;

                if (engine->config->debug.TurboSpeed.value()) {
                    partyInputSpeed.x += dx * 12;
                    partyInputSpeed.y += dy * 12;
                } else {
                    partyInputSpeed.x += dx;
                    partyInputSpeed.y += dy;
                }

                partyIsWalking = true;
            } break;

            case PARTY_RunForward:
            {
                float sin_y = sinf(2 * M_PI * pParty->_viewYaw / 2048.0);
                float cos_y = cosf(2 * M_PI * pParty->_viewYaw / 2048.0);

                float dx = cos_y * pParty->walkSpeed * fWalkSpeedMultiplier;
                float dy = sin_y * pParty->walkSpeed * fWalkSpeedMultiplier;

                if (pParty->bFlying) {
                    if (engine->config->debug.TurboSpeed.value()) {
                        partyInputSpeed.x += dx * 24;
                        partyInputSpeed.y += dy * 24;
                    } else {
                        partyInputSpeed.x += 4 * dx;
                        partyInputSpeed.y += 4 * dy;
                    }
                } else if (partyAtHighSlope && floorFaceId == -1) {
                    partyInputSpeed.x += dx;
                    partyInputSpeed.y += dy;
                    partyIsWalking = true;
                } else {
                    if (engine->config->debug.TurboSpeed.value()) {
                        partyInputSpeed.x += dx * 12;
                        partyInputSpeed.y += dy * 12;
                    } else {
                        partyInputSpeed.x += 2 * dx;
                        partyInputSpeed.y += 2 * dy;
                    }

                    partyIsRunning = true;
                }
            } break;

            case PARTY_WalkBackward: {
                float sin_y = sinf(2 * M_PI * pParty->_viewYaw / 2048.0);
                float cos_y = cosf(2 * M_PI * pParty->_viewYaw / 2048.0);

                float dx = cos_y * pParty->walkSpeed * fBackwardWalkSpeedMultiplier;
                partyInputSpeed.x -= dx;

                float dy = sin_y * pParty->walkSpeed * fBackwardWalkSpeedMultiplier;
                partyInputSpeed.y -= dy;
                partyIsWalking = true;
            } break;

            case PARTY_RunBackward:
            {
                float sin_y = sinf(2 * M_PI * pParty->_viewYaw / 2048.0);
                float cos_y = cosf(2 * M_PI * pParty->_viewYaw / 2048.0);

                float dx = cos_y * pParty->walkSpeed * fBackwardWalkSpeedMultiplier;
                float dy = sin_y * pParty->walkSpeed * fBackwardWalkSpeedMultiplier;

                if (pParty->bFlying) {
                    partyInputSpeed.x -= 4 * dx;
                    partyInputSpeed.y -= 4 * dy;
                } else {
                    partyInputSpeed.x -= dx;
                    partyInputSpeed.y -= dy;
                    partyIsWalking = true;
                }
            } break;

            case PARTY_CenterView:
                pParty->_viewPitch = 0;
                break;

            case PARTY_LookUp:
                pParty->_viewPitch += engine->config->settings.VerticalTurnSpeed.value();
                if (pParty->_viewPitch > 128) pParty->_viewPitch = 128;
                if (pParty->hasActiveCharacter())
                    pParty->activeCharacter().playReaction(SPEECH_LOOK_UP);
                break;

            case PARTY_LookDown:
                pParty->_viewPitch -= engine->config->settings.VerticalTurnSpeed.value();
                if (pParty->_viewPitch < -128) pParty->_viewPitch = -128;
                if (pParty->hasActiveCharacter())
                    pParty->activeCharacter().playReaction(SPEECH_LOOK_DOWN);
                break;

            case PARTY_Jump:
                if ((!partyAtHighSlope || floorFaceId != -1) &&
                    // to avoid jump hesitancy when moving downhill
                    (!partyNotTouchingFloor || (partyCloseToGround && partyInputSpeed.z <= 0)) &&
                    pParty->jump_strength &&
                    !(gameType() == GAME_TYPE_MM8 ? bool(pParty->uFlags & PARTY_FLAG_WATER_DAMAGE) :
                                                    (partyIsOnWater && partyNotOnModel && !waterWalkActive)) &&
                    !(pParty->uFlags & PARTY_FLAG_BURNING)) {
                    partyNotTouchingFloor = true;
                    partyInputSpeed.z += pParty->jump_strength * 96.0f;
                    // boost party upwards slightly so we dont "land" straight away
                    pParty->pos.z += 1;
                }
                break;

            case PARTY_Land:
                if (pParty->bFlying)
                    pParty->uFlags |= PARTY_FLAG_LANDING;
                pPartyActionQueue->uNumActions = 0;
                break;

            default:
                assert(false);
        }
    }

    // Behaviour divergence from vanilla - now treat landing process as flying down for consistency
    if (pParty->uFlags & PARTY_FLAG_LANDING || flyDown) {
        if (pParty->FlyActive() || engine->IsUnderwater()) {
            pParty->bFlying = false;
            if (engine->IsUnderwater() ||
                pParty->pPartyBuffs[PARTY_BUFF_FLY].isGM ||
                (pParty->pCharacters[pParty->pPartyBuffs[PARTY_BUFF_FLY].caster].mana > 0 || engine->config->debug.AllMagic.value())) {
                partyOldFlightZ = pParty->pos.z;
                partyInputSpeed.z = -pParty->walkSpeed * 4;
                pParty->bFlying = true;
                noFlightBob = true;
                if (flyDown)
                    pParty->uFlags &= ~(PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING);
            }
        }
    }

    if (partyInputSpeed.xy().lengthSqr() < 400 && !partyAtHighSlope) {
        partyInputSpeed.y = 0;
        partyInputSpeed.x = 0;
    }

    Vec3f partyNewPos = pParty->pos;

    //-------------------------------------------
    if (pParty->bFlying) {
        // bob up and down in the air
        if (noFlightBob) {
            partyNewPos.z = partyOldFlightZ;
        } else {
            partyNewPos.z = partyOldFlightZ + 4 * TrigLUT.cos(gameTimer->time().realtimeMilliseconds());
        }

        pParty->uFallStartZ = partyNewPos.z;
    } else if (partyNewPos.z < currentGroundLevel) {
        partyNewPos.z = currentGroundLevel;
        partyInputSpeed.z = 0;
        pParty->uFallStartZ = currentGroundLevel;
        partyOldFlightZ = partyNewPos.z;
    } else {
        partyOldFlightZ = partyNewPos.z;
    }
    //------------------------------------------

    if (partyNotTouchingFloor && !pParty->bFlying) {  // add gravity
        partyInputSpeed.z += -2.0f * gameTimer->dt().ticks() * GetGravityStrength();
    } else if (!partyNotTouchingFloor) {
        if (floorFaceId == -1) {
            // rolling down the hill
            // how it's done: you get a little bit pushed in the air along
            // terrain normal, getting in the air and falling to the gravity,
            // gradually sliding downwards. nice trick
            partyNewPos.z = currentGroundLevel;
            if (partyAtHighSlope) {
                Vec3f v98 = pOutdoor->pTerrain.normalByPos(partyNewPos);
                partyInputSpeed.z += (8 * -(gameTimer->dt().ticks() * (int)GetGravityStrength()));
                float dotp = std::abs(dot(partyInputSpeed, v98));
                partyInputSpeed += dotp * v98;
            }
        }
    }

    if (partyNotTouchingFloor) {
        if (!engine->IsUnderwater() && partyInputSpeed.z <= 0) {
            if (partyInputSpeed.z < -500 && !pParty->bFlying &&
                pParty->pos.z - currentGroundLevel > 1000 &&
                !pParty->FeatherFallActive() &&
                !(pParty->uFlags & (PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING))) {  // falling scream
                partyMotionFallingScream();
            }
        }
    } else {
      pParty->uFallStartZ = partyNewPos.z;
    }

    // has the party collided with a outdoor model
    bool partyHasHitModel = false;

    float savedZSpeed = partyInputSpeed.z;
    // horizontal
    partyInputSpeed.z = 0;
    ProcessPartyCollisionsODM(&partyNewPos, &partyInputSpeed, &floorFaceId, &partyNotOnModel, &partyHasHitModel, &triggerID);
    collision_state.horizontalPid = collision_state.pid;
    // vertical - only when horizonal motion hasnt caused height gain
    if (partyNewPos.z <= pParty->pos.z) {
        partyInputSpeed = Vec3f(0, 0, savedZSpeed);
        ProcessPartyCollisionsODM(&partyNewPos, &partyInputSpeed, &floorFaceId, &partyNotOnModel, &partyHasHitModel, &triggerID);
    }

    if (!partyNotTouchingFloor || partyCloseToGround) {
        pParty->setAirborne(false);
    } else {
        pParty->setAirborne(true);
    }

    Vec3f partyOldPosition = pParty->pos;
    Vec2i partyOldGridPos = worldToGrid(pParty->pos);
    Vec2i partyNewGridPos = worldToGrid(partyNewPos);

    // this gets if tile is not water
    bool partyCurrentOnLand = !pOutdoor->pTerrain.isWaterByGrid(partyOldGridPos);
    bool partyNewXOnLand = !pOutdoor->pTerrain.isWaterByGrid({partyNewGridPos.x, partyOldGridPos.y});
    bool partyNewYOnLand = !pOutdoor->pTerrain.isWaterByGrid({partyOldGridPos.x, partyNewGridPos.y});

    // -(update party co-ords)---------------------------------------
    bool notWater = false;
    if (partyNewGridPos == partyOldGridPos && partyCurrentOnLand/*partyNewXOnLand && partyNewYOnLand*/)
        notWater = true;

    if (!partyNotOnModel)
        notWater = true;

    if (notWater) {
        pParty->pos.x = partyNewPos.x;
        pParty->pos.y = partyNewPos.y;

        pParty->velocity.z = partyInputSpeed.z;

        pParty->pos.z = partyNewPos.z;
        pParty->sPartySavedFlightZ = partyOldFlightZ;

        pParty->uFlags &= ~(PARTY_FLAG_BURNING | PARTY_FLAG_WATER_DAMAGE);
    } else {
        // we are on/approaching water tile
        bool waterMoveX;
        bool waterMoveY;

        if (pParty->bFlying || !partyCloseToGround || waterWalkActive || !partyCurrentOnLand) {
            waterMoveX = 1;
        } else {
            waterMoveX = partyNewXOnLand != 0;
        }

        bool partyDrowningFlag = false;

        if (!pParty->bFlying && partyCloseToGround && !waterWalkActive) {
            if (partyCurrentOnLand) {
                waterMoveY = partyNewYOnLand != 0;
            } else {
                partyDrowningFlag = true;
                waterMoveY = true;
            }
        } else {
            waterMoveY = true;
        }

        if (waterMoveX) pParty->pos.x = partyNewPos.x;
        if (waterMoveY) pParty->pos.y = partyNewPos.y;

        if (waterMoveY || waterMoveX) {
            if (waterWalkActive) {
                pParty->uFlags &= ~PARTY_FLAG_STANDING_ON_WATER;
                if ((!partyNewXOnLand || !partyNewYOnLand) && !pParty->bFlying)
                    pParty->uFlags |= PARTY_FLAG_STANDING_ON_WATER;
            }
        }

        pParty->pos.z = partyNewPos.z;
        pParty->velocity.z = partyInputSpeed.z;
        pParty->sPartySavedFlightZ = partyOldFlightZ;

        pParty->uFlags &= ~(PARTY_FLAG_BURNING | PARTY_FLAG_WATER_DAMAGE);

        if (partyDrowningFlag && !pParty->LevitateActive()) {
            int pTerrainHeight = pOutdoor->pTerrain.heightByPos(pParty->pos);
            if (pParty->pos.z <= pTerrainHeight + 1)
                pParty->uFlags |= PARTY_FLAG_WATER_DAMAGE;
        }
    }

    // height restriction
    if (pParty->pos.z > 8160) {
        pParty->uFallStartZ = 8160;
        pParty->pos.z = 8160;
    }

    // new ground level
    float newFloorLevel = ODM_GetFloorLevel(partyNewPos, &partyIsOnWater, &floorFaceId);
    float newGroundLevel = newFloorLevel + 1;
    partyNewPos.z = std::max(partyNewPos.z, newGroundLevel);

    // Falling damage
    if (!triggerID ||
        (partyMotionFaceEvent(triggerID, triggerPid), pParty->pos.x == partyNewPos.x) &&
        pParty->pos.y == partyNewPos.y && pParty->pos.z == partyNewPos.z) {
        if (((pParty->pos.z <= newGroundLevel || partyHasHitModel) && savedZSpeed < 0)) {
            pParty->velocity.z = 0;

            if (partyIsOnWater && savedZSpeed < -400.0f) { // Require that we have a bit of impact into water surface to cause a splash
                // -400 chosen so that it is just under z impact speed from standing jump
                // SpriteObject::createSplashObject(partyNewPos);
                partyMotionSplash();
            }

            if (!partyHasHitModel)
                pParty->pos.z = newGroundLevel;
            if (pParty->uFallStartZ - partyNewPos.z > 512 && !partyHasFeatherFall &&
                (partyNewPos.z <= newGroundLevel || partyHasHitModel) &&
                !engine->IsUnderwater()) {
                if (pParty->uFlags & (PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING)) {
                    pParty->uFlags &= ~(PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING);
                } else {
                    partyMotionFallDamage(pParty->uFallStartZ - pParty->pos.z);
                }
            }
            pParty->uFallStartZ = partyNewPos.z;
        }
        if (ceilingFaceID && pParty->pos.z < ceilingHeight && (pParty->height + pParty->pos.z) >= ceilingHeight) {
            pParty->pos.z = ceilingHeight - pParty->height - 1;
            pParty->sPartySavedFlightZ = pParty->pos.z;
        }
    }

    // walking / running sounds ------------------------
    if (engine->config->settings.WalkSound.value() && !partyMotionDryRun()) {
        bool canStartNewSound = !pAudioPlayer->isWalkingSoundPlays();

        // Start sound processing only when actual movement is performed to avoid stopping sounds on high FPS
        if (gameTimer->dt()) {
            // TODO(Nik-RE-dev): use calculated velocity of party and walk/run flags instead of delta
            int walkDelta = (partyOldPosition - pParty->pos).length();

            if (walkDelta < 2) {
                // mute the walking sound when stopping
                pAudioPlayer->stopWalkingSounds();
            } else {
                // Delta limits for running/walking has been changed. Previously:
                // - for run limit was >= 16
                // - for walk limit was >= 8
                // - stop sound if delta < 8
                if (!partyNotTouchingFloor || partyCloseToGround) {
                    bool isModelWalk = !partyNotOnModel && pParty->floor_face_id != -1 &&
                                       pOutdoor->faces[pParty->floor_face_id].Visible();
                    SoundId sound = SOUND_Invalid;
                    if (partyIsRunning) {
                        if (walkDelta >= 4) {
                            if (isModelWalk) {
                                sound = SOUND_RunWood;
                            } else {
                                sound = walkSoundForTileset(pOutdoor->pTerrain.tilesetByPos(partyOldPosition), true);
                            }
                        }
                    } else if (partyIsWalking) {
                        if (walkDelta >= 2) {
                            if (isModelWalk) {
                                sound = SOUND_RunWood;
                            } else {
                                sound = walkSoundForTileset(pOutdoor->pTerrain.tilesetByPos(partyOldPosition), false);
                            }
                        }
                    }

                    if (sound != pParty->currentWalkingSound) {
                        pAudioPlayer->stopWalkingSounds();
                        canStartNewSound = true;
                    }
                    if (sound != SOUND_Invalid && canStartNewSound) {
                        pParty->currentWalkingSound = sound;
                        pAudioPlayer->playWalkSound(sound);
                    }
                } else {
                    pAudioPlayer->stopWalkingSounds();
                }
            }
        }
    }
}

int GetCeilingHeight(int Party_X, signed int Party_Y, int Party_ZHeight, int *pFaceID) {
    std::array<int, 20> face_indices{};
    std::array<int, 20> ceiling_height_level{};
    face_indices[0] = -1;
    ceiling_height_level[0] = 10000;  // no ceiling

    int ceiling_count = 1;

    for (BSPModel &model : pOutdoor->pBModels) {
        if (!model.boundingBox.containsXY(Party_X, Party_Y))
            continue;

        for (int faceId : model.faces) {
            BLVFace &face = pOutdoor->faces[faceId];
            if (face.Ethereal())
                continue;

            if (face.polygonType != POLYGON_Ceiling && face.polygonType != POLYGON_InBetweenCeilingAndWall)
                continue;

            if (!face.boundingBox.containsXY(Party_X, Party_Y))
                continue;

            int slack = engine->config->debug.FloorChecksEps.value();
            if (!face.Contains(Vec3f(Party_X, Party_Y, 0), model.index, slack, FACE_XY_PLANE))
                continue;

            if (ceiling_count >= 20)
                break;

            int height_level;
            if (face.polygonType == POLYGON_Ceiling) {
                height_level = pOutdoor->vertices[face.vertexIds[0]].z;
            } else {
                height_level = face.zCalc.calculate(Party_X, Party_Y);
            }

            ceiling_height_level[ceiling_count] = height_level;
            face_indices[ceiling_count] = face.faceId;

            ++ceiling_count;
        }
    }

    if (!ceiling_count) {
        *pFaceID = 0;
        return ceiling_height_level[0];
    }

    int result_idx = 0;
    for (int i = 0; i < ceiling_count; ++i) {
        if (ceiling_height_level[i] == ceiling_height_level[0]) {
            result_idx = i;
        } else if (ceiling_height_level[i] < ceiling_height_level[0] && ceiling_height_level[0] > Party_ZHeight + 15) {
            result_idx = i;
        } else if (ceiling_height_level[i] > ceiling_height_level[0] && ceiling_height_level[i] <= Party_ZHeight + 15) {
            result_idx = i;
        }
    }

    if (result_idx != 0) {
        *pFaceID = face_indices[result_idx];
        return ceiling_height_level[result_idx];
    } else {
        *pFaceID = 0;
        return ceiling_height_level[result_idx];
    }
}

//----- (00464851) --------------------------------------------------------
void OutdoorLocation::SetUnderwaterFog() {
    weather.fogWeakDistance = 50;
    weather.fogStrongDistance = 2000;
    // day_fogrange_3 = 25000;
}

//----- (004706C6) --------------------------------------------------------
void UpdateActors_ODM() {
    if (engine->config->debug.NoActors.value())
        return;  // uNumActors = 0;

    for (Actor &actor : pActors) {
        if (actor.aiState == Removed || actor.aiState == Disabled ||
            actor.aiState == Materializing || !actor.moveSpeed)
                continue;

        bool Water_Walk = supertypeForMonsterId(actor.monsterInfo.id) == MONSTER_SUPERTYPE_WATER_ELEMENTAL;

        actor.sectorId = 0;

        bool uIsFlying = actor.monsterInfo.flying;
        if (!actor.CanAct())
            uIsFlying = 0;

        bool Slope_High = pOutdoor->pTerrain.isSlopeTooHighByPos(actor.pos);
        int Floor_Face_Id = -1;
        bool uIsOnWater = false;
        float Floor_Level = ODM_GetFloorLevel(actor.pos, &uIsOnWater, &Floor_Face_Id);
        bool Actor_On_Terrain = Floor_Face_Id == -1;

        bool uIsAboveFloor = (actor.pos.z > (Floor_Level + 1));

        // make bloodsplat when the ground is hit
        if (!actor.donebloodsplat) {
            if (actor.aiState == Dead || actor.aiState == Dying) {
                if (actor.pos.z < Floor_Level + 30) { // 30 to provide small error / rounding factor
                    if (pMonsterStats->infos[actor.monsterInfo.id].bloodSplatOnDeath) {
                        if (engine->config->graphics.BloodSplats.value()) {
                            float splatRadius = actor.radius * engine->config->graphics.BloodSplatsMultiplier.value();
                            EngineIocContainer::ResolveDecalBuilder()->AddBloodsplat(Vec3f(actor.pos.x, actor.pos.y, Floor_Level + 30), colorTable.Red, splatRadius);
                        }
                        actor.donebloodsplat = true;
                    }
                }
            }
        }

        if (actor.aiState == Dead && uIsOnWater && !uIsAboveFloor) {
            actor.aiState = Removed;
            continue;
        }

        // MOVEMENT
        if (actor.currentActionAnimation == ANIM_Walking) {
            int Actor_Speed = actor.moveSpeed;
            if (actor.buffs[ACTOR_BUFF_SLOWED].Active())
                Actor_Speed = Actor_Speed * 0.5;
            if (actor.aiState == Fleeing || actor.aiState == Pursuing)
                Actor_Speed *= 2;
            if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_WAIT)
                Actor_Speed *= debug_turn_based_monster_movespeed_mul;
            if (Actor_Speed > 1000)
                Actor_Speed = 1000;

            actor.velocity.x = TrigLUT.cos(actor.yawAngle) * Actor_Speed;
            actor.velocity.y = TrigLUT.sin(actor.yawAngle) * Actor_Speed;
            if (uIsFlying)
                actor.velocity.z = TrigLUT.sin(actor.pitchAngle) * Actor_Speed;
        } else {
            actor.velocity.x *= 0.83923339843f;
            actor.velocity.y *= 0.83923339843f;
            if (uIsFlying)
                actor.velocity.z *= 0.83923339843f;
        }

        // BELOW FLOOR - POP UPWARDS
        if (actor.pos.z < Floor_Level) {
            actor.pos.z = Floor_Level;
            actor.velocity.z = uIsFlying != 0 ? 0x14 : 0;
        }
        // GRAVITY
        if (!uIsAboveFloor || uIsFlying) {
            if (Slope_High && !uIsAboveFloor && Actor_On_Terrain) {
                actor.pos.z = Floor_Level;
                Vec3f Terrain_Norm = pOutdoor->pTerrain.normalByPos(actor.pos);
                int Gravity = GetGravityStrength();

                actor.velocity.z += -16 * gameTimer->dt().ticks() * Gravity; //TODO(pskelton): common gravity code extract
                float v73 = std::abs(dot(Terrain_Norm, actor.velocity)) * 2.0f;

                actor.velocity.x += v73 * Terrain_Norm.x;
                actor.velocity.y += v73 * Terrain_Norm.y;
                actor.yawAngle -= 32;
                // actor.vVelocity.z += fixpoint_mul(v73, Terrain_Norm.z);
            }
        } else {
            actor.velocity.z -= gameTimer->dt().ticks() * GetGravityStrength();
        }

        // ARMAGEDDON PANIC
        // TODO(captainurist): the push is a fixed amount per frame for a fixed number of frames, so how far the actors
        // fly depends on the frame rate. Armageddon should give them an acceleration that's applied over frame time.
        if (pParty->armageddon_timer && actor.CanBeDamaged() && pParty->armageddonForceCount > 0) {
            actor.velocity.x += grng->random(100) - 50;
            actor.velocity.y += grng->random(100) - 50;
            actor.velocity.z += grng->random(100) - 20;
            actor.aiState = InPain;
            actor.yawAngle += grng->random(32) - 16;
            actor.UpdateAnimation();
        }

        // TODO(pskelton): this cancels out the above - is this intended
        // MOVING TOO SLOW
        if (actor.velocity.xy().lengthSqr() < 400 && Slope_High == 0) {
            actor.velocity.y = 0;
            actor.velocity.x = 0;
        }

        // COLLISIONS
        ProcessActorCollisionsODM(actor, uIsFlying);

        // WATER TILE CHECKING
        if (!Water_Walk) {
            // tile on (1) tile heading (2)
            bool tile1IsLand, tile2IsLand;
            tile1IsLand = !pOutdoor->pTerrain.isWaterByPos(actor.pos);
            tile2IsLand = !pOutdoor->pTerrain.isWaterByPos(actor.pos + actor.velocity);
            if (!uIsFlying && tile1IsLand && !tile2IsLand) {
                // approaching water - turn away
                if (actor.CanAct()) {
                    actor.yawAngle -= 32;
                    actor.currentActionTime = 0_ticks;
                    actor.currentActionLength = 128_ticks;
                    actor.aiState = Fleeing;
                }
            }
            if (!uIsFlying && !tile1IsLand && !uIsAboveFloor && Actor_On_Terrain) {
                // on water and shouldnt be
                bool tileTestLand = false;  // reset land found
                Vec2i gridPos = worldToGrid(actor.pos);
                for (int i = gridPos.x - 1; i <= gridPos.x + 1; i++) {
                    // scan surrounding cells for land
                    for (int j = gridPos.y - 1; j <= gridPos.y + 1; j++) {
                        tileTestLand = !pOutdoor->pTerrain.isWaterByGrid({i, j});
                        if (tileTestLand) {  // found land
                            Vec2i target = gridToWorld({i, j});
                            if (actor.CanAct()) {  // head to land
                                actor.yawAngle = TrigLUT.atan2(target.x - actor.pos.x,
                                                                             target.y - actor.pos.y);
                                actor.currentActionTime = 0_ticks;
                                actor.currentActionLength = 128_ticks;
                                actor.aiState = Fleeing;
                                break;
                            }
                        }
                    }
                    if (tileTestLand)  // break out nested loop
                        break;
                }
                if (!tileTestLand) {
                    // no land found so drowning damage
                    // actor.sCurrentHP -= 1;
                    // logger->Warning("DROWNING");
                }
            }
        }
    }
}

/**
 * @offset 0x47A384
 */
static void loadAndPrepareODMInternal(MapId mapid) {
    assert(gameType() == GAME_TYPE_MM8 || isMapOutdoor(mapid)); // MM8 map ids are outside the MM7 ranges, see DoPrepareWorld.

    bool outdoor_was_respawned;
    unsigned int respawn_interval = 0;
    std::string mapFilename;

    // thisa->AllocSoftwareDrawBuffers();
    pWeather->bRenderSnow = false;
    GetAlertStatus(); // Result unused.
    pParty->_delayedReactionTimer = 0_ticks;
    mapFilename = pMapTable->pInfos[mapid].fileName;
    const MapData &mapData = pMapTable->pInfos[mapid];
    respawn_interval = mapData.respawnIntervalDays;

    pOutdoor->weather.flags &= ~MAP_WEATHER_FOGGY;
    pOutdoor->Initialize(mapFilename, pParty->GetPlayingTime().toDays() + 1, respawn_interval, &outdoor_was_respawned);

    if (!(engineFlags & ENGINE_LOADING_SAVEGAME)) {
        Actor::InitializeActors();
        SpriteObject::InitializeSpriteObjects();
    }
    engineFlags &= ~ENGINE_LOADING_SAVEGAME;

    if (outdoor_was_respawned) {
        for (const SpawnPoint &spawn : pOutdoor->pSpawnPoints) {
            if (spawn.type == OBJECT_Actor) {
                SpawnEncounter(mapData, spawn);
            } else {
                SpawnRandomTreasure(mapData, spawn);
            }
        }
        RespawnGlobalDecorations();
    }
    pOutdoor->PrepareDecorations();
    arrangeSpriteObjects();
    pGameLoadingUI_ProgressBar->Progress();
    pOutdoor->InitalizeActors(mapid);
    pWeather->Initialize();
    pCamera3D->_viewYaw = pParty->_viewYaw;
    pCamera3D->_viewPitch = pParty->_viewPitch;
    pOutdoor->UpdateSunlightVectors();
}

void loadAndPrepareODM(MapId mapid, bool bLoading) {
    pGameLoadingUI_ProgressBar->Reset(8);
    uCurrentlyLoadedLevelType = LEVEL_OUTDOOR;

    loadAndPrepareODMInternal(mapid);
    if (!bLoading)
        if (std::optional<PartyPlacement> placement = engine->_pendingTransition->resolvePlacement())
            placeParty(*placement);

    viewparams->_443365();
    PlayLevelMusic();

    //  level decoration sound
    for (int decorIdx : decorationsWithSound) {
        const DecorationData *decoration = pDecorationTable->decoration(pLevelDecorations[decorIdx].uDecorationDescID);
        pAudioPlayer->playSound(decoration->uSoundID, SOUND_MODE_PID, Pid(OBJECT_Decoration, decorIdx));
    }
}

// returns 0xXXYYZZ fog color
Color GetLevelFogColor() {
    assert(uCurrentlyLoadedLevelType == LEVEL_OUTDOOR);

    if (engine->IsUnderwater())
        return colorTable.Eucalyptus;

    if (pOutdoor->weather.flags & MAP_WEATHER_FOGGY) {
        if (pWeather->bNight) {  // night-time fog
            if (false) {
                MM_ERROR("decompilation can be inaccurate, please send savegame to Nomad");
                assert(false);
            }
            if (pWeather->bNight) {
                return colorTable.DarkGray;
            } else {
                return Color();
            }
        } else {
            int64_t v1 = (int64_t)((1.0 - pOutdoor->fFogDensity) * 200.0 +
                                   pOutdoor->fFogDensity * 31.0);
            int out = v1 & 0xFF;
            return Color(out, out, out);
        }
    }

    return Color();
}

//----- (00436A6D) --------------------------------------------------------
double OutdoorLocation::GetPolygonMinZ(RenderVertexSoft *pVertices, unsigned int unumverts) {
    double result = FLT_MAX;
    for (unsigned i = 0; i < unumverts; i++)
        if (pVertices[i].vWorldPosition.z < result)
            result = pVertices[i].vWorldPosition.z;
    return result;
}

//----- (00436A40) --------------------------------------------------------
double OutdoorLocation::GetPolygonMaxZ(RenderVertexSoft *pVertex, unsigned int unumverts) {
    double result = FLT_MIN;
    for (unsigned i = 0; i < unumverts; i++)
        if (pVertex[i].vWorldPosition.z > result)
            result = pVertex[i].vWorldPosition.z;
    return result;
}

