#pragma once

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <span>

#include "Engine/mm7_data.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/SpawnPoint.h"
#include "Engine/LocationInfo.h"

#include "Core/Time/Time.h"

#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Plane.h"
#include "Library/Geometry/BBox.h"

#include "LocationFunctions.h"
#include "FaceEnums.h"

struct BspRenderer;
struct IndoorLocation;
struct MapData;

struct BSPNode {
    int uFront;
    int uBack;
    int16_t uBSPFaceIDOffset;
    int16_t uNumBSPFaces;
};

struct BLVLight {
    Vec3f vPosition;
    int16_t uRadius = 0;
    char uRed = 0;
    char uGreen = 0;
    char uBlue = 0;
    char uType = 0;
    int16_t uAtributes = 0; // & 0x08    doesn't light faces
    int16_t uBrightness = 0;
};

struct BLVDoor {
    DoorAttributes attributes;
    uint32_t doorId;
    Duration timeSinceTriggered;
    Vec3f direction; // Float direction vector
    int32_t moveLength;
    int32_t openSpeed; // In map units per real-time second.
    int32_t closeSpeed; // In map units per real-time second.
    int16_t *pVertexIDs;
    int16_t *pFaceIDs;
    int16_t *pSectorIDs;
    int16_t *pDeltaUs;
    int16_t *pDeltaVs;
    std::vector<Vec3f> offsets;
    uint16_t numVertices;
    uint16_t numFaces;
    uint16_t numSectors;
    uint16_t numOffsets;
    DoorState state;
};

struct BLVMapOutline {
    uint16_t uVertex1ID;
    uint16_t uVertex2ID;
    uint16_t uFace1ID;
    uint16_t uFace2ID;
    int16_t sZ;
    uint16_t uFlags;
};

struct FlatFace {
    std::array<float, 104> u;
    std::array<float, 104> v;
};


struct BLVFaceExtra {
    int faceId; // was index into pIndoor->faces
    uint16_t additionalBitmapId; // TODO(captainurist): why is this one unused?
    int16_t textureDeltaU;
    int16_t textureDeltaV;
    int16_t cogNumber;
    uint16_t eventId;
};


struct BLVFace {
    /**
     * @return                          Texture U and V axes for this face.
     * @offset 0x498A41
     */
    [[nodiscard]] std::pair<Vec3f, Vec3f> textureUV() const;

    void SetTexture(std::string_view filename);

    /**
     * @offset 0x4AE5BA
     */
    const std::shared_ptr<GraphicsImage> &GetTexture() const;

    inline bool Invisible() const {
        return attributes & FACE_IsInvisible;
    }
    inline bool Visible() const { return !Invisible(); }
    inline bool isPortal() const { return attributes & FACE_IsPortal; }
    inline bool isFluid() const { return attributes & FACE_IsFluid; }
    inline bool Indoor_sky() const {
        return attributes & FACE_INDOOR_SKY;
    }
    inline bool Clickable() const {
        return attributes & FACE_CLICKABLE;
    }
    inline bool Pressure_Plate() const {
        return attributes & FACE_PRESSURE_PLATE;
    }
    inline bool Ethereal() const { return attributes & FACE_ETHEREAL; }

    inline bool IsAnimated() const {
        return this->attributes & FACE_ANIMATED;
    }
    inline void ToggleIsAnimated() {
        this->attributes = this->attributes & FACE_ANIMATED
                                ? this->attributes & ~FACE_ANIMATED
                                : this->attributes | FACE_ANIMATED;
    }

    /**
     * @param[out] points               Coordinate storage. The storage is populated by the coordinates of this
     *                                  face's vertices projected onto this face's primary plane.
     * @param model_idx                 Model that this face belongs to, or `MODEL_INDOOR` for faces in indoor
     *                                  locations.
     * @param override_plane            Plane override.
     * @see BLVFace::Contains
     */
    void Flatten(FlatFace *points, int model_idx, FaceAttributes override_plane = 0) const;

    /**
     * @param pos                       Point to check.
     * @param model_idx                 Model that this face belongs to, or `MODEL_INDOOR` for faces in indoor
     *                                  locations.
     * @param slack                     If a point is at most `slack` units away from the edge, it'll still be
     *                                  considered to be lying on the edge.
     * @param override_plane            Plane override. By default the check is performed in the face's primary plane
     *                                  that is set in attributes, but this behavior can be overridden by e.g. passing
     *                                  `FACE_XY_PLANE`.
     * @return                          Whether the point lies inside this polygon, if projected on the face's
     *                                  primary plane.
     */
    bool Contains(const Vec3f &pos, int model_idx, int slack = 0, FaceAttributes override_plane = 0) const;

    Planef facePlane;
    PlaneZCalcf zCalc;
    FaceAttributes attributes;

    /** Indices into the vertex array for this face's vertices. Indoor faces index `IndoorLocation::vertices`, outdoor
     * faces index `OutdoorLocation::vertices`. */
    std::vector<int> vertexIds;

    /** U (horizontal) texture coordinates for each vertex, in texture pixels. */
    std::vector<int16_t> textureUs;

    /** V (vertical) texture coordinates for each vertex, in texture pixels. */
    std::vector<int16_t> textureVs;

    std::shared_ptr<GraphicsImage> texture; // Face texture, or empty if this face is animated.
    int animationId = 0; // Index into pTextureFrameTable for animated faces.
    int texunit = -1;
    int texlayer = -1;

    int sectorId = 0;
    int backSectorId = 0;
    BBoxf boundingBox;
    PolygonType polygonType = POLYGON_Invalid;

    bool hasHintOnlyEvent();

    int faceId; // Index into IndoorLocation::faces or OutdoorLocation::faces.
    uint16_t additionalBitmapId; // TODO(captainurist): why is this one unused?
    int16_t textureDeltaU;
    int16_t textureDeltaV;
    int16_t cogNumber;
    uint16_t eventId;
};



struct BLVSector {
    // Note that all spans below point into `IndoorLocation::sectorData` or `IndoorLocation::sectorLightData`.

    SectorFlags flags;
    std::span<uint16_t> floorIds; // Indices into `IndoorLocation::faces` for floor faces.
    std::span<uint16_t> wallIds; // Indices into `IndoorLocation::faces` for wall faces.
    std::span<uint16_t> ceilingIds; // Indices into `IndoorLocation::faces` for ceiling faces.
    std::span<uint16_t> portalIds; // Indices into `IndoorLocation::faces` for portal faces.
    std::span<uint16_t> nonBspFaceIds; // Subspan of `faceIds` for faces not in BSP tree, stored first in `faceIds`.
    std::span<uint16_t> faceIds; // Indices into `IndoorLocation::faces` for BSP traversal.
    std::span<uint16_t> decorationIds; // Indices into `pLevelDecorations`.
    std::span<uint16_t> lightIds; // Indices into `IndoorLocation::lights`.
    int16_t minAmbientLightLevel; // Minimum ambient light level, might actually be max ambient dim.
    int16_t firstBspNode; // Index into `IndoorLocation::nodes`, or -1 if none.
    BBoxf boundingBox; // Axis-aligned bounding box of this sector.
};

struct IndoorLocation {
    /**
     * @offset 0x46259C
     */
    inline IndoorLocation() {
        this->decal_builder = EngineIocContainer::ResolveDecalBuilder();
        this->spell_fx_renderer = EngineIocContainer::ResolveSpellFxRenderer();
    }

    /**
     * @param sX                        X coordinate.
     * @param sY                        Y coordinate.
     * @param sZ                        Z coordinate.
     * @return                          Sector id at (X,Y,Z), or zero if (X,Y,Z) is outside the level bounds.
     * @offset 0x49AC17
     */
    int GetSector(float sX, float sY, float sZ);
    int GetSector(const Vec3f &pos) {
        return GetSector(pos.x, pos.y, pos.z);
    }

    /**
     * @offset 0x498B15
     */
    void Release();

    /**
     * @offset 0x498E0A
     */
    void Load(std::string_view filename, int num_days_played, int respawn_interval_days, bool *indoor_was_respawned);

    /**
     * @offset 0x441BD4
     */
    void Draw();

    /**
     * @offset 0x4488F7
     */
    void toggleLight(signed int uLightID, unsigned int bToggle);

    /**
     * @offset 0x440B44
     */
    void DrawIndoorFaces();

    /**
     * @offset 0x43FA33
     */
    void PrepareDecorationsRenderList_BLV(unsigned int uDecorationID, int uSectorID);

    std::string filename;
    unsigned int bLoaded = 0;
    std::vector<Vec3f> vertices;
    std::vector<BLVFace> faces;
    std::vector<BLVSector> sectors;
    std::vector<BLVLight> lights;
    std::vector<BLVDoor> doors;
    std::vector<BSPNode> nodes;
    std::vector<BLVMapOutline> mapOutlines;
    std::vector<uint16_t> sectorData;
    std::vector<int16_t> doorsData;
    std::vector<uint16_t> sectorLightData;
    std::vector<SpawnPoint> pSpawnPoints;
    LocationInfo dlv;
    Time lastVisitTime;
    std::array<char, 875> _visible_outlines;
    char padding;

    DecalBuilder *decal_builder = nullptr;
    SpellFxRenderer *spell_fx_renderer = nullptr;
};

extern IndoorLocation *pIndoor;

struct BLVRenderParams {
    /**
     * @offset 0x4407D9
     */
    void Reset();

    // TODO(pskelton): move to party?
    int uPartySectorID = 0;
    int uPartyEyeSectorID = 0;

    Recti viewportRect;
    unsigned int uNumFacesRenderedThisFrame = 0;
};
extern BLVRenderParams *pBLVRenderParams;

// int sub_4AAEA6_transform(RenderVertexSoft *a1);

/**
 * @offset 0x46BDF1
 */
void BLV_UpdateUserInputAndOther();

/**
 * @param pos                           Actor's position.
 * @param uSectorID                     Actor's sector id.
 * @param[out] pFaceID                  Id of the closest floor/ceiling face for the provided position, or `-1`
 *                                      if wrong sector is supplied or actor is out of bounds. Pass `nullptr` to ignore.
 * @return                              Float Z coordinate of the floor/ceiling face for the given position.
 *                                      If wrong sector is supplied or actor is out of bounds, `-30000` is
 *                                      returned. If vertically transitioning between sectors '-29000' is returned.
 * @offset 0x46CEC3
 */
float BLV_GetFloorLevel(const Vec3f &pos, int uSectorID, int *pFaceID = nullptr);

/**
 * Initialises all door geometry into starting position on load.
 */
void BLV_InitialiseDoors();
/**
 * Updates all door geometry into current position and plays sounds if moving.
 * 
 * @offset 0x46F228
 */
void BLV_UpdateDoors();
/**
 * Updates the geomtry position of the supplied door. 
 * 
 * @param door                          Pointer to door to update.
 * @param distance                      Distance the door is displaced. 0 is open, door->uMoveLength when closed.
 */
void BLV_UpdateDoorGeometry(BLVDoor *door, int distance);

/**
 * @offset 0x46F90C
 */
void BLV_UpdateActors();

/**
 * @offset 0x472866
 */
void BLV_ProcessPartyActions();

/**
 * @offset 0x449A49
 */
void switchDoorAnimation(unsigned int uDoorID, DoorAction a2);

/**
 * @offset 0x4088E9
 */
int CalcDistPointToLine(int a1, int a2, int a3, int a4, int a5, int a6);

/**
 * Works out what the camera sees in an indoor location. Fills `pBspRenderer` with the visible faces and sectors, and
 * `pBLVRenderParams` with the party's sectors. Also marks all faces of the visible sectors as seen, and the map shows
 * them from then on. The party has to be inside the level.
 */
void updateVisibleSectors();

/**
 * @offset 0x43F39E
 */
void PrepareDrawLists_BLV();

/**
 * @offset 0x460A78
 */
void loadAndPrepareBLV(MapId mapid, bool bLoading);

// TODO(captainurist): Rename to spawnRestEncounter.
/**
 * @offset 0x45063B
 *
 * Spawns a rest encounter's monsters near the party. Spawns nothing while `GetAlertStatus()` is true.
 *
 * @param mapData                       Map whose encounter to spawn.
 * @param encounterIndex                Index into `mapData.encounters`.
 * @return                              Whether a spot for the monsters was found.
 */
bool SpawnEncounterMonsters(const MapData &mapData, int encounterIndex);

// TODO(captainurist): Rename to dropTreasureAt.
/**
 * @offset 0x450521
 */
int DropTreasureAt(ItemTreasureLevel trs_level, RandomItemType trs_type, Vec3f pos, uint16_t facing);

// TODO(captainurist): Rename to spawnTreasureAt.
/**
 * @offset 0x44FFD8
 *
 * Spawns gold, an item, an artifact or nothing at an item spawn point.
 *
 * @param mapData                       Map whose treasure level remaps the spawn point's treasure level.
 * @param spawn                         Item spawn point.
 */
void SpawnRandomTreasure(const MapData &mapData, const SpawnPoint &spawn);

/**
 * @offset 0x43F515
 */
void FindBillboardsLightLevels_BLV();

/**
 * @todo looks like this also works for ceilings, reflect in docs?
 *
 * @param pos                           Actor's position.
 * @param[in,out] pSectorID             Actor's cached sector id. If the cached sector id is no longer valid (e.g. an
 *                                      actor has already moved to another sector), then the new sector id is returned
 *                                      in this output parameter. If the actor moves out of level bounds (this happens),
 *                                      then this parameter is set to 0.
 * @param[out] pFaceID                  Id of the floor face on which the actor is standing, or `-1` if actor is outside
 *                                      the level boundaries. Pass `nullptr` to ignore.
 * @return                              Z coordinate for the floor at (X, Y), `-30000` if actor is outside the
 *                                      level boundaries, or `-29000` if the position is inside a vertical portal
 *                                      opening between sectors and there is no real floor underneath.
 */
float GetIndoorFloorZ(const Vec3f &pos, int *pSectorID, int *pFaceID = nullptr);

/**
 * @offset 0x0047272C.
 *
 * Same as `GetIndoorFloorZ`, but also tries jiggling the party around a bit if the collision point couldn't be
 * found.
 *
 * @see GetIndoorFloorZ
 */
float GetApproximateIndoorFloorZ(const Vec3f &pos, int *pSectorID, int *pFaceID = nullptr);

/**
 * @param target                         Vec3f of position to check line of sight to
 * @param from                           Vec3f of position to check line of sight from
 *
 * @return                              True if line of sight clear to target
 * @offset 0x407A1C
 */
bool Check_LineOfSight(const Vec3f &target, const Vec3f &from);


/**
 * @param target                         Vec3f of position to check line of sight to
 * @param from                           Vec3f of position to check line of sight from
 *
 * @return                              True if line of sight obscurred by level geometery
 */
bool Check_LOS_Obscurred_Indoors(const Vec3f &target, const Vec3f &from);

/**
 * @param target                         Vec3f of position to check line of sight to
 * @param from                           Vec3f of position to check line of sight from
 *
 * @return                              True if line of sight obscurred by outdoor models
 */
bool Check_LOS_Obscurred_Outdoors_Bmodels(const Vec3f &target, const Vec3f &from);
