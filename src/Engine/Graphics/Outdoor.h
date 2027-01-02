#pragma once

#include <array>
#include <vector>
#include <string>
#include <memory>

#include "Engine/SpawnPoint.h"
#include "Engine/MapEnums.h"
#include "Engine/PartyPlacement.h"
#include "Engine/LocationInfo.h"

#include "Core/Time/Time.h"

#include "Library/Color/Color.h"

#include "BSPModel.h"
#include "MapWeather.h"
#include "LocationFunctions.h"
#include "OutdoorTerrain.h"

struct DecalBuilder;
struct SpellFxRenderer;
struct TileData;
struct RenderVertexSoft;

struct DMap {
    uint8_t field0 = 0;
    uint8_t field1 = 0;
};

struct OutdoorLocation {
    OutdoorLocation();
    ~OutdoorLocation();
    // int New_SKY_NIGHT_ID;

    /**
     * @offset 0x47A59E
     */
    void ExecDraw();
    void PrepareDecorationsRenderList_ODM();

    /**
     * Adds billboards, particles and lights for the sprite objects in view, both outdoors and indoors.
     *
     * @offset 0x47AF11, 0x44028F
     */
    void DrawSpriteObjects();

    /**
     * @offset 0x47CDE2
     */
    void CreateDebugLocation();

    /**
     * @offset 0x47CF9C
     */
    void Release();
    void Load(std::string_view filename, int days_played, int respawn_interval_days, bool *outdoors_was_respawned);

    /**
     * @offset 0x47EF60
     */
    int UpdateDiscoveredArea(Vec2i gridPos);

    /**
     * @offset 0x47F04C
     */
    bool IsMapCellFullyRevealed(signed int a2, signed int a3);

    /**
     * @offset 0x47F097
     */
    bool IsMapCellPartiallyRevealed(signed int a2, signed int a3);

    /**
     * @offset 0x47F138
     */
    bool PrepareDecorations();

    /**
     * @offset 0x47F2D3
     */
    bool InitializeActors(MapId a1);

    /**
     * @offset 0x488E23
     */
    double GetFogDensityByTime();

    /**
     * @offset 0x488F5C
     */
    bool Initialize(std::string_view filename, int days_played,
                    int respawn_interval_days,
                    bool * outdoors_was_respawned);
    // bool Release2();

    /**
     * @offset 0x48902E
     *
     * @param partyX                    Party x position, out of bounds when foot travel is possible.
     * @param partyY                    Party y position.
     * @return                          Neighbouring map the party walks into, and the start point it arrives at.
     *                                  Map is MAP_INVALID when there is nowhere to go.
     */
    // TODO(captainurist): also sets uDefaultTravelTime_ByFoot and clears party flags as a side effect, and the travel
    //                     dialog calls it every frame just to draw the map name. Split the lookup from the commit.
    MapDestination getTravelDestination(int partyX, int partyY);

    /**
     * @offset 0x4892E6
     */
    void UpdateSunlightVectors();

    /**
     * @offset 0x4893C1
     */
    void UpdateFog();
    int getNumFoodRequiredToRestInCurrentPos(const Vec3f &pos);

    /**
     * @offset 0x489487
     */
    void SetFog();

    /**
     * @offset 0x464851
     */
    void SetUnderwaterFog();

    /**
     * @offset 0x441CFF
     */
    void Draw();

    /**
     * @offset 0x436A40
     */
    double GetPolygonMaxZ(RenderVertexSoft *pVertex, unsigned int unumverts);

    /**
     * @offset 0x436A6D
     */
    double GetPolygonMinZ(RenderVertexSoft *pVertices, unsigned int unumverts);

    /**
     * @offset 0x41F54A
     */
    static void LoadActualSkyFrame();

    BLVFace &face(Pid pid) {
        assert(pid.type() == OBJECT_Face);
        return faces[pid.id()];
    }

    std::string sky_texture_filename;
    OutdoorTerrain pTerrain;

    std::vector<Vec3f> vertices;
    std::vector<BLVFace> faces;

    std::vector<BSPModel> pBModels;
    std::vector<Pid> pFaceIDLIST;
    std::array<uint32_t, 128 * 128> pOMAP;
    std::shared_ptr<GraphicsImage> sky_texture; // signed int sSky_TextureID;
    std::vector<SpawnPoint> pSpawnPoints;
    LocationInfo ddm;
    Time lastVisitTime;
    MapWeather weather;
    std::array<std::array<uint8_t, 11>, 88> uFullyRevealedCellOnMap;
                                          // The inner array is 11
                                          // bytes long, because every bit is
                                          // used for a separate cell, so in the
                                          // end it's 11 * 8 bits = 88 values
    std::array<std::array<uint8_t, 11>, 88> uPartiallyRevealedCellOnMap;
    int max_terrain_dimming_level = 0;
    Vec3f vSunlight;
    float fFogDensity = 0;
    int uLastSunlightUpdateMinute = 0;

    DecalBuilder *decal_builder = nullptr;
    SpellFxRenderer *spell_fx_renderer = nullptr;
};

extern OutdoorLocation *pOutdoor;

/**
 * @offset 0x46BE0A
 */
void ODM_UpdateUserInputAndOther();
float ODM_GetFloorLevel(const Vec3f &pos, bool *pOnWater, int *faceId);
int GetCeilingHeight(int Party_X, signed int Party_Y, int Party_ZHeight,
                     int *pFaceID);

/**
 * @offset 0x4706C6
 */
void UpdateActors_ODM();

/**
 * @offset 0x473893
 */
void ODM_ProcessPartyActions();

/**
 * @offset 0x4610AA
 */
void loadAndPrepareODM(MapId mapid, bool bLoading);
Color GetLevelFogColor();
