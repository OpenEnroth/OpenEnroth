#include "Engine/Graphics/Indoor.h"

#include <cmath>
#include <algorithm>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <tuple>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/AssetsManager.h"
#include "Engine/Evt/Processor.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/BspRenderer.h"
#include "Engine/Graphics/Collisions.h"
#include "Engine/Graphics/DecalBuilder.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/Lighting.h"
#include "Engine/Graphics/LightsStack.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Tables/TextureFrameTable.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Random/Random.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Party.h"
#include "Engine/PartyPlacement.h"
#include "Engine/PartyStep.h"
#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Resources/LOD.h"
#include "Engine/SaveLoad.h"

#include "GUI/GUIProgressBar.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Logger/Logger.h"
#include "Library/LodFormats/LodFormats.h"

#include "Utility/SmallVector.h"
#include "Utility/String/Ascii.h"
#include "Utility/Math/TrigLut.h"
#include "Utility/Exception.h"


IndoorLocation *pIndoor = nullptr;
BLVRenderParams *pBLVRenderParams = new BLVRenderParams;

// TODO(captainurist): move to SoundEnums.h?
static constexpr IndexedArray<SoundId, MAP_FIRST, MAP_LAST> pDoorSoundIDsByLocationID = {
    {MAP_EMERALD_ISLAND,            SOUND_wood_door0101},
    {MAP_HARMONDALE,                SOUND_wood_door0101},
    {MAP_ERATHIA,                   SOUND_wood_door0101},
    {MAP_TULAREAN_FOREST,           SOUND_wood_door0101},
    {MAP_DEYJA,                     SOUND_wood_door0101},
    {MAP_BRACADA_DESERT,            SOUND_wood_door0101},
    {MAP_CELESTE,                   SOUND_wood_door0101},
    {MAP_PIT,                       SOUND_wood_door0101},
    {MAP_EVENMORN_ISLAND,           SOUND_wood_door0101},
    {MAP_MOUNT_NIGHON,              SOUND_wood_door0101},
    {MAP_BARROW_DOWNS,              SOUND_wood_door0101},
    {MAP_LAND_OF_THE_GIANTS,        SOUND_wood_door0101},
    {MAP_TATALIA,                   SOUND_wood_door0101},
    {MAP_AVLEE,                     SOUND_wood_door0101},
    {MAP_SHOALS,                    SOUND_wood_door0101},
    {MAP_DRAGON_CAVES,              SOUND_stone_door0301},
    {MAP_LORD_MARKHAMS_MANOR,       SOUND_wood_door0201},
    {MAP_BANDIT_CAVES,              SOUND_wood_door0401},
    {MAP_HAUNTED_MANSION,           SOUND_wood_door0501},
    {MAP_TEMPLE_OF_THE_MOON,        SOUND_wood_door0301},
    {MAP_CASTLE_HARMONDALE,         SOUND_wood_door0501},
    {MAP_WHITE_CLIFF_CAVE,          SOUND_wood_door0201},
    {MAP_ERATHIAN_SEWERS,           SOUND_stone_door0101},
    {MAP_FORT_RIVERSTRIDE,          SOUND_wood_door0201},
    {MAP_TULAREAN_CAVES,            SOUND_wood_door0101},
    {MAP_CLANKERS_LABORATORY,       SOUND_wood_door0501},
    {MAP_HALL_OF_THE_PIT,           SOUND_wood_door0501},
    {MAP_WATCHTOWER_6,              SOUND_wood_door0401},
    {MAP_SCHOOL_OF_SORCERY,         SOUND_wood_door0501},
    {MAP_RED_DWARF_MINES,           SOUND_wood_door0501},
    {MAP_WALLS_OF_MIST,             SOUND_wood_door0301},
    {MAP_TEMPLE_OF_THE_LIGHT,       SOUND_wood_door0101},
    {MAP_BREEDING_ZONE,             SOUND_stone_door0301},
    {MAP_TEMPLE_OF_THE_DARK,        SOUND_stone_door0401},
    {MAP_GRAND_TEMPLE_OF_THE_MOON,  SOUND_wood_door0101},
    {MAP_GRAND_TEMPLE_OF_THE_SUN,   SOUND_stone_door0101},
    {MAP_THUNDERFIST_MOUNTAIN,      SOUND_stone_door0401},
    {MAP_MAZE,                      SOUND_stone_door0301},
    {MAP_STONE_CITY,                SOUND_wood_door0401},
    {MAP_COLONY_ZOD,                SOUND_wood_door0201},
    {MAP_MERCENARY_GUILD,           SOUND_stone_door0501},
    {MAP_TIDEWATER_CAVERNS,         SOUND_wood_door0301},
    {MAP_WINE_CELLAR,               SOUND_wood_door0101},
    {MAP_TITANS_STRONGHOLD,         SOUND_wood_door0101},
    {MAP_TEMPLE_OF_BAA,             SOUND_wood_door0101},
    {MAP_HALL_UNDER_THE_HILL,       SOUND_wood_door0101},
    {MAP_LINCOLN,                   SOUND_wood_door0101},
    {MAP_CASTLE_GRYPHONHEART,       SOUND_wood_door0101},
    {MAP_CASTLE_NAVAN,              SOUND_wood_door0101},
    {MAP_CASTLE_LAMBENT,            SOUND_wood_door0101},
    {MAP_CASTLE_GLOAMING,           SOUND_wood_door0101},
    {MAP_DRAGONS_LAIR,              SOUND_wood_door0101},
    {MAP_BARROW_VII,                SOUND_wood_door0101},
    {MAP_BARROW_IV,                 SOUND_wood_door0101},
    {MAP_BARROW_II,                 SOUND_wood_door0101},
    {MAP_BARROW_XIV,                SOUND_wood_door0101},
    {MAP_BARROW_III,                SOUND_wood_door0101},
    {MAP_BARROW_IX,                 SOUND_wood_door0101},
    {MAP_BARROW_VI,                 SOUND_wood_door0101},
    {MAP_BARROW_I,                  SOUND_wood_door0101},
    {MAP_BARROW_VIII,               SOUND_wood_door0101},
    {MAP_BARROW_XIII,               SOUND_wood_door0101},
    {MAP_BARROW_X,                  SOUND_stone_door0301},
    {MAP_BARROW_XII,                SOUND_wood_door0301},
    {MAP_BARROW_V,                  SOUND_stone_door0101},
    {MAP_BARROW_XI,                 SOUND_wood_door0101},
    {MAP_BARROW_XV,                 SOUND_wood_door0101},
    {MAP_ZOKARRS_TOMB,              SOUND_stone_door0301},
    {MAP_NIGHON_TUNNELS,            SOUND_wood_door0301},
    {MAP_TUNNELS_TO_EEOFOL,         SOUND_stone_door0101},
    {MAP_WILLIAM_SETAGS_TOWER,      SOUND_wood_door0101},
    {MAP_WROMTHRAXS_CAVE,           SOUND_wood_door0101},
    {MAP_HIDDEN_TOMB,               SOUND_stone_door0301},
    {MAP_STRANGE_TEMPLE,            SOUND_wood_door0301},
    {MAP_SMALL_HOUSE,               SOUND_stone_door0101},
    {MAP_ARENA,                     SOUND_wood_door0101}
};

//----- (0043F39E) --------------------------------------------------------
void PrepareDrawLists_BLV() {
    pBLVRenderParams->Reset();
    uNumBillboardsToDraw = 0;

    pMobileLightsStack->uNumLightsActive = 0;
    //pStationaryLightsStack->uNumLightsActive = 0;
    engine->StackPartyTorchLight();

    pBspRenderer->Render();

    pOutdoor->DrawSpriteObjects();
    pOutdoor->PrepareActorsDrawList();

     for (unsigned i = 0; i < pBspRenderer->uNumVisibleNotEmptySectors; ++i) {
         int sectorId = pBspRenderer->pVisibleSectorIDs_toDrawDecorsActorsEtcFrom[i];
         BLVSector *sector = &pIndoor->sectors[pBspRenderer->pVisibleSectorIDs_toDrawDecorsActorsEtcFrom[i]];

        for (uint16_t decorationId : sector->decorationIds)
            pIndoor->PrepareDecorationsRenderList_BLV(decorationId, sectorId);
     }

    FindBillboardsLightLevels_BLV();
}


//----- (004407D9) --------------------------------------------------------
void BLVRenderParams::Reset() {
    this->uPartySectorID = pIndoor->GetSector(pParty->pos);
    this->uPartyEyeSectorID = pIndoor->GetSector(pParty->pos + Vec3f(0, 0, pParty->eyeLevel));

    if (!this->uPartySectorID)
        assert(false);  // shouldnt happen, please provide savegame


    this->viewportRect = pViewport;

    this->uNumFacesRenderedThisFrame = 0;
}


//----- (00440B44) --------------------------------------------------------
void IndoorLocation::DrawIndoorFaces() {
    render->DrawIndoorFaces();
}



//----- (00441BD4) --------------------------------------------------------
void IndoorLocation::Draw() {
    PrepareDrawLists_BLV();
    if (pBLVRenderParams->uPartySectorID)
        DrawIndoorFaces();
    render->TransformBillboards();
    engine->DrawParticles();
    trail_particle_generator.UpdateParticles();
}

//----- (004AE5BA) --------------------------------------------------------
const std::shared_ptr<GraphicsImage> &BLVFace::GetTexture() const {
    if (this->IsAnimated()) {
        return pTextureFrameTable->animationFrame(this->animationId, animTimer->time());
    } else {
        return this->texture;
    }
}

void BLVFace::SetTexture(std::string_view filename) {
    if (this->IsAnimated()) {
        this->animationId = pTextureFrameTable->animationId(filename);
        if (this->animationId != -1)
            return;

        // Failed to find animated texture so disable
        this->ToggleIsAnimated();
    }

    this->texture = assets->getBitmap(filename);
    this->texlayer = -1;
    this->texunit = -1;
}

//----- (00498B15) --------------------------------------------------------
void IndoorLocation::Release() {
    this->doorsData.clear();
    this->sectorData.clear();
    this->sectorLightData.clear();
    this->pSpawnPoints.clear();
    this->sectors.clear();
    this->faces.clear();
    this->vertices.clear();
    this->nodes.clear();
    this->doors.clear();
    this->lights.clear();
    this->mapOutlines.clear();

    render->ReleaseBSP();

    this->bLoaded = 0;
}

void IndoorLocation::toggleLight(signed int sLightID, unsigned int bToggle) {
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR &&
        (sLightID <= pIndoor->lights.size() - 1) && (sLightID >= 0)) {
        if (bToggle) {
            pIndoor->lights[sLightID].uAtributes &= 0xFFFFFFF7;
        } else {
            pIndoor->lights[sLightID].uAtributes |= 8;
        }
    }
}

//----- (00498E0A) --------------------------------------------------------
void IndoorLocation::Load(std::string_view filename, int num_days_played, int respawn_interval_days, bool *indoor_was_respawned) {
    decal_builder->Reset(0);
    engine->particle_engine->ResetParticles();

    assert(!bLoaded); // BLV is already loaded!

    auto blv_filename = std::string(filename);
    blv_filename.replace(blv_filename.length() - 4, 4, ".blv");

    this->filename = std::string(filename);

    Release();

    bLoaded = true;

    std::string dlv_filename = fmt::format("{}.dlv", filename.substr(0, filename.size() - 4));

    if (gameType() == GAME_TYPE_MM8) {
        // MM8's indoor terrain snapshot (`.blv`) has two extra fields vs MM7's, see `IndoorLocation_MM8`.
        IndoorLocation_MM8 location;
        deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(blv_filename)), &location); // read throws.
        reconstruct(location, this);

        // MM8's indoor delta (.dlv), see IndoorDelta_MM8. A new game pre-seeds pMapDeltas with an unspawned copy of
        // every map (lastRespawnDay == 0), so the delta is trusted only after one real respawn.
        IndoorDelta_MM8 delta;
        auto it = pMapDeltas.find(dlv_filename);
        bool usedPersistedDelta = false;
        if (it != pMapDeltas.end()) {
            try {
                deserialize(lod::decodeMaybeCompressed(it->second), &delta, tags::context(location));
                usedPersistedDelta = delta.header.info.lastRespawnDay != 0;
            } catch (const Exception &e) {
                MM_ERROR("Failed to load '{}', respawning location: {}", dlv_filename, e.what());
            }
        }
        if (usedPersistedDelta) {
            *indoor_was_respawned = false;
        } else {
            deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(dlv_filename)), &delta, tags::context(location));
            *indoor_was_respawned = true;
        }
        reconstruct(delta, this);

        // The Earth Lord's hub climbs to the lift by floating steps, each joined to the next by an invisible ramp (faces 226-253,
        // 253 the first one off the hub). The data flags the ramps untouchable. The floor lookup and the collisions skip
        // untouchable faces, so the party drops through a ramp into the pit.
        if (pMapTable->GetMapInfo(filename) == MAP_MM8_PRISON_OF_THE_LORD_OF_EARTH && faces.size() > 253) {
            for (int faceId = 226; faceId <= 253; faceId++)
                faces[faceId].attributes &= ~FACE_ETHEREAL;
        }

        // A delta with lastRespawnDay == 0 is never trusted on reload, see above.
        if (*indoor_was_respawned) {
            dlv.lastRespawnDay = num_days_played;
            dlv.respawnCount++; // One or more on every map the original has visited.
        }
    } else {
        IndoorLocation_MM7 location;
        deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(blv_filename)), &location); // read throws if file doesn't exist.
        reconstruct(location, this);

        // TODO(captainurist): this should be a data patch.
        if (pMapTable->GetMapInfo(filename) == MAP_TEMPLE_OF_BAA && faces.size() > 406)
            faces[406].SetTexture("T6s1bs"); // The wall beside a doorway, "T1S2B" in the 1.0 games.lod. The Millennium Edition's games.lod retextures it to match the rest of the room.

        bool respawnInitial = false; // Perform initial location respawn?
        bool respawnTimed = false; // Perform timed location respawn?
        IndoorDelta_MM7 delta;
        if (Blob blob = lod::decodeMaybeCompressed(pMapDeltas.at(dlv_filename))) {
            try {
                deserialize(blob, &delta, tags::context(location));

                // Level was changed externally and we have a save there? Don't crash, just respawn.
                if (delta.header.totalFacesCount > 0 && delta.header.decorationCount > 0 &&
                    (delta.header.totalFacesCount != faces.size() || delta.header.decorationCount != pLevelDecorations.size()))
                    respawnInitial = true;

                // Entering the level for the 1st time?
                if (delta.header.info.lastRespawnDay == 0)
                    respawnInitial = true;

                if (engineFlags & ENGINE_LOADING_SAVEGAME)
                    respawn_interval_days = 0x1BAF800;

                if (!respawnInitial && num_days_played - delta.header.info.lastRespawnDay >= respawn_interval_days && pMapTable->GetMapInfo(filename) != MAP_CASTLE_HARMONDALE)
                    respawnTimed = true;
            } catch (const Exception &e) {
                MM_ERROR("Failed to load '{}', respawning location: {}", dlv_filename, e.what());
                respawnInitial = true;
            }
        }

        assert(respawnInitial + respawnTimed <= 1);

        if (respawnInitial) {
            deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(dlv_filename)), &delta, tags::context(location));
            *indoor_was_respawned = true;
        } else if (respawnTimed) {
            auto header = delta.header;
            auto visibleOutlines = delta.visibleOutlines;
            deserialize(lod::decodeMaybeCompressed(pGames_LOD->read(dlv_filename)), &delta, tags::context(location));
            delta.header = header;
            delta.visibleOutlines = visibleOutlines;
            *indoor_was_respawned = true;
        } else {
            *indoor_was_respawned = false;
        }

        reconstruct(delta, this);

        // TODO(captainurist): this should be a data patch.
        // The tunnel under the prison bed opens at the bottom of a steep chute, and the party can't get low enough there
        // to fit under the wall above the opening. These are the wall strips around the opening and the tunnel ceiling
        // just inside. This comes after reconstruct(delta) because the .dlv and saves carry face attributes.
        if (pMapTable->GetMapInfo(filename) == MAP_CASTLE_HARMONDALE && faces.size() > 4606)
            for (int faceId : {385, 386, 387, 388, 405, 4602, 4606})
                faces[faceId].attributes |= FACE_ETHEREAL;

        if (respawnTimed || respawnInitial)
            dlv.lastRespawnDay = num_days_played;
        if (respawnTimed)
            dlv.respawnCount++;
    }
}

//----- (0049AC17) --------------------------------------------------------
int IndoorLocation::GetSector(float sX, float sY, float sZ) {
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR)
        return 0;

    if (sectors.size() < 2)
        return 0;

    gch::small_vector<uint16_t, 32> foundFaces; // Floor faces whose horizontal projection contains the point.
    int backupboundingsector = 0;
    std::optional<int> foundSector;
    bool singleSectorFound = false;

    // loop through sectors
    for (unsigned i = 1; i < sectors.size(); ++i) {
        BLVSector *pSector = &sectors[i];

        if (!pSector->boundingBox.intersectsCuboid(Vec3f(sX, sY, sZ), Vec3f(5, 5, 64)))
            continue;  // outside sector bounding

        if (!backupboundingsector) backupboundingsector = i;

        // nothing in sector to check against so skip
        if (pSector->floorIds.empty() && pSector->portalIds.empty()) continue;

        if (!foundSector) {
            foundSector = i;
            singleSectorFound = true;
        } else if (*foundSector != i) {
            singleSectorFound = false;
        }

        // loop over floor and portal faces
        for (uint16_t faceId : std::array {pSector->floorIds, pSector->portalIds} | std::views::join) {
            BLVFace *pFace = &faces[faceId];
            if (pFace->polygonType != POLYGON_Floor && pFace->polygonType != POLYGON_InBetweenFloorAndWall)
                continue;

            // add found faces into store
            if (pFace->Contains(Vec3f(sX, sY, 0), MODEL_INDOOR, engine->config->debug.FloorChecksEps.value(), FACE_XY_PLANE))
                foundFaces.push_back(faceId);
        }
    }

    // only one face found
    if (foundFaces.size() == 1)
        return this->faces[foundFaces[0]].sectorId;

    // only one sector found
    if (singleSectorFound) return *foundSector;

    // No face found - outside of level
    if (foundFaces.empty()) {
        static std::set<std::tuple<int, int, int>> reported;  // one line per distinct whole-unit position
        const bool isNew = reported.insert({static_cast<int>(sX), static_cast<int>(sY), static_cast<int>(sZ)}).second;
        if (!backupboundingsector) {
            if (isNew)
                MM_WARNING("GetSector fail: {}, {}, {}", sX, sY, sZ);
            return 0;
        } else {
            if (isNew)
                MM_WARNING("GetSector fail: {}, {}, {}  Returning backup sector bounding!", sX, sY, sZ);
            return backupboundingsector;
        }
    }

    // when multiple possibilities are found - cycle through and use the closer one to party
    int pSectorID = 0, backupID = 0;
    int MinZDist = INT32_MAX, backupDist = INT32_MAX;
    int CalcZDist = MinZDist;
    for (uint16_t faceId : foundFaces) {
        // calc distance between this face and party
        if (this->faces[faceId].polygonType == POLYGON_Floor)
            CalcZDist = sZ - this->vertices[this->faces[faceId].vertexIds[0]].z;
        if (this->faces[faceId].polygonType == POLYGON_InBetweenFloorAndWall)
            CalcZDist = sZ - this->faces[faceId].zCalc.calculate(sX, sY);

        // use this face if its smaller than the current min - prefer faces below party
        if (CalcZDist < MinZDist) {
            if (CalcZDist >= 0) {
                pSectorID = this->faces[faceId].sectorId;
                MinZDist = CalcZDist;
            } else {
                backupID = this->faces[faceId].sectorId;
                backupDist = std::abs(CalcZDist);
            }
        }
    }

    if (pSectorID == 0) {
        if (backupID == 0) {
            // TODO(captainurist): asserts are on in release builds, so the line below is unreachable. Work out
            //                     whether every face can really be above the party here, and drop it if not.
            assert(false); // doesnt choose - so default to first - SHOULDNT GET HERE
            pSectorID = this->faces[foundFaces[0]].sectorId;
        } else {
            // there is a face above the party to use
            pSectorID = backupID;
        }
    }

    return pSectorID;
}

//----- (00498A41) --------------------------------------------------------
std::pair<Vec3f, Vec3f> BLVFace::textureUV() const {
    // TODO(captainurist): code looks very similar to stru314::computeBasis
    Vec3f u;
    Vec3f v;

    if (this->polygonType == POLYGON_VerticalWall) {
        u = Vec3f(-this->facePlane.normal.y, this->facePlane.normal.x, 0);
        v = Vec3f(0, 0, -1);
    } else if (this->polygonType == POLYGON_Floor ||
               this->polygonType == POLYGON_Ceiling) {
        u = Vec3f(1, 0, 0);
        v = Vec3f(0, -1, 0);
    } else if (this->polygonType == POLYGON_InBetweenFloorAndWall || this->polygonType == POLYGON_InBetweenCeilingAndWall) {
        if (std::abs(this->facePlane.normal.z) < 0.70863342285f) { // Was 46441 fixpoint
            u = Vec3f(-this->facePlane.normal.y, this->facePlane.normal.x, 0);
            u.normalize();
            v = Vec3f(0, 0, -1);
        } else {
            u = Vec3f(1, 0, 0);
            v = Vec3f(0, -1, 0);
        }
    }

    if (this->attributes & FACE_FlipNormalU)
        u = -u;
    if (this->attributes & FACE_FlipNormalV)
        v = -v;
    return {u, v};
}

void BLVFace::Flatten(FlatFace *points, int model_idx, FaceAttributes override_plane) const {
    assert(!override_plane ||
            override_plane == FACE_XY_PLANE || override_plane == FACE_YZ_PLANE || override_plane == FACE_XZ_PLANE);

    FaceAttributes plane = override_plane;
    if (!plane)
        plane = this->attributes & (FACE_XY_PLANE | FACE_YZ_PLANE | FACE_XZ_PLANE);

    auto do_flatten = [&](auto &&vertex_accessor) {
        if (plane & FACE_XY_PLANE) {
            for (int i = 0; i < this->vertexIds.size(); i++) {
                points->u[i] = vertex_accessor(i).x;
                points->v[i] = vertex_accessor(i).y;
            }
        } else if (plane & FACE_XZ_PLANE) {
            for (int i = 0; i < this->vertexIds.size(); i++) {
                points->u[i] = vertex_accessor(i).x;
                points->v[i] = vertex_accessor(i).z;
            }
        } else {
            for (int i = 0; i < this->vertexIds.size(); i++) {
                points->u[i] = vertex_accessor(i).y;
                points->v[i] = vertex_accessor(i).z;
            }
        }
    };

    if (model_idx == MODEL_INDOOR) {
        do_flatten([&](int index) -> const auto &{
            return pIndoor->vertices[this->vertexIds[index]];
        });
    } else {
        do_flatten([&](int index) -> const auto &{
            return pOutdoor->vertices[this->vertexIds[index]];
        });
    }
}

bool BLVFace::Contains(const Vec3f &pos, int model_idx, int slack, FaceAttributes override_plane) const {
    assert(!override_plane ||
            override_plane == FACE_XY_PLANE || override_plane == FACE_YZ_PLANE || override_plane == FACE_XZ_PLANE);

    // TODO(captainurist): uncomment this
    // float d = std::abs(this->facePlane.signedDistanceTo(pos.toFloat()));
    // assert(d < 0.01f);

    if (this->vertexIds.size() < 3)
        return false; // This does happen.

    FaceAttributes plane = override_plane;
    if (!plane)
        plane = this->attributes & (FACE_XY_PLANE | FACE_YZ_PLANE | FACE_XZ_PLANE);

    FlatFace points;
    Flatten(&points, model_idx, plane);

    float u;
    float v;
    if (plane & FACE_XY_PLANE) {
        u = pos.x;
        v = pos.y;
    } else if (plane & FACE_YZ_PLANE) {
        u = pos.y;
        v = pos.z;
    } else {
        u = pos.x;
        v = pos.z;
    }

#if 0
    // Old algo for reference.
    bool inside = false;
    for (int i = 0, j = this->numVertices - 1; i < this->numVertices; j = i++) {
        if ((points.v[i] > v) == (points.v[j] > v))
            continue;

        float edge_x = points.u[i] + (points.u[j] - points.u[i]) * (v - points.v[i]) / (points.v[j] - points.v[i]);
        if (u < edge_x)
            inside = !inside;
    }
    return inside;
#endif

    // The polygons we're dealing with are convex, so instead of the usual ray casting algorithm we can simply
    // check that the point in question lies on the same side relative to all of the polygon's edges.
    int sign = 0;
    for (int i = 0, j = this->vertexIds.size() - 1; i < this->vertexIds.size(); j = i++) {
        float a_u = points.u[j] - points.u[i];
        float a_v = points.v[j] - points.v[i];
        float b_u = u - points.u[i];
        float b_v = v - points.v[i];
        float cross_product = a_u * b_v - a_v * b_u; // That's |a| * |b| * sin(a,b)
        if (fuzzyIsNull(cross_product))
            continue;

        if (slack > 0) {
            // distance(point, line) = (a x b) / |a|,
            // so the condition below just checks that distance is less than slack.
            float a_len_sqr = a_u * a_u + a_v * a_v;
            if (cross_product * cross_product < a_len_sqr * slack * slack)
                continue;
        }

        int cross_sign = static_cast<int>(cross_product > 0) * 2 - 1;

        if (sign == 0) {
            sign = cross_sign;
        } else if (sign != cross_sign) {
            return false;
        }
    }

    // sign == 0 means we got an invalid polygon, so we return false in this case
    // (invalid polygons don't contain points).
    return sign != 0;
}


bool BLVFace::hasHintOnlyEvent() {
    return isHintOnlyEvent(this->eventId);
}

void BLV_InitialiseDoors() {
    for (unsigned i = 0; i < pIndoor->doors.size(); ++i) {
        auto *door = &pIndoor->doors[i];
        int distance = 0;
        if (door->state == DOOR_OPEN) {
            distance = 0;
        } else if (door->state == DOOR_OPENING) {
            distance = door->moveLength - (door->timeSinceTriggered.realtimeMilliseconds() * door->openSpeed / 1000);
            if (distance <= 0) {
                distance = 0;
                door->state = DOOR_OPEN;
            }
        } else if (door->state == DOOR_CLOSED || door->attributes & DOOR_TRIGGERED) {
            distance = door->moveLength;
        } else if (door->state == DOOR_CLOSING) {
            distance = door->timeSinceTriggered.realtimeMilliseconds() * door->closeSpeed / 1000;
            if (distance >= door->moveLength) {
                distance = door->moveLength;
                door->state = DOOR_CLOSED;
            }
        } else {
            assert(false && "Invalid door state when initalising doors - please provide a save game");
        }

        BLV_UpdateDoorGeometry(door, distance);
    }
}

void BLV_UpdateDoors() {
    SoundId eDoorSoundID = SOUND_wood_door0101;
    // pDoorSoundIDsByLocationID covers MM7's maps only. MM8 maps have no door sounds catalogued, fall back to the default.
    if (engine->_currentLoadedMapId != MAP_INVALID && pDoorSoundIDsByLocationID.indices().contains(engine->_currentLoadedMapId))
        eDoorSoundID = pDoorSoundIDsByLocationID[engine->_currentLoadedMapId];

    // loop over all doors
    for (unsigned i = 0; i < pIndoor->doors.size(); ++i) {
        BLVDoor *door = &pIndoor->doors[i];

        // door not moving currently
        if (door->state == DOOR_OPEN || door->state == DOOR_CLOSED)
            continue;

        bool shouldPlaySound = !(door->attributes & DOOR_NOSOUND) && door->numVertices != 0;

        door->timeSinceTriggered += gameTimer->dt();

        int closeDistance = 0;
        if (door->state == DOOR_CLOSING) {
            closeDistance = door->timeSinceTriggered.realtimeMilliseconds() * door->closeSpeed / 1000;

            if (closeDistance >= door->moveLength) {
                closeDistance = door->moveLength;
                door->state = DOOR_CLOSED;
                if (shouldPlaySound)
                    pAudioPlayer->playSound(doorClosedSound(eDoorSoundID), SOUND_MODE_PID, Pid(OBJECT_Door, i));
            } else if (shouldPlaySound) {
                pAudioPlayer->playSound(eDoorSoundID, SOUND_MODE_PID, Pid(OBJECT_Door, i));
            }
        } else {
            assert(door->state == DOOR_OPENING);

            int openDistance = door->timeSinceTriggered.realtimeMilliseconds() * door->openSpeed / 1000;
            if (openDistance >= door->moveLength) {
                closeDistance = 0;
                door->state = DOOR_OPEN;
                if (shouldPlaySound)
                    pAudioPlayer->playSound(doorClosedSound(eDoorSoundID), SOUND_MODE_PID, Pid(OBJECT_Door, i));
            } else {
                closeDistance = door->moveLength - openDistance;
                if (shouldPlaySound)
                    pAudioPlayer->playSound(eDoorSoundID, SOUND_MODE_PID, Pid(OBJECT_Door, i));
            }
        }

        BLV_UpdateDoorGeometry(door, closeDistance);
    }
}

void BLV_UpdateDoorGeometry(BLVDoor* door, int distance) {
    // adjust verts to how open the door is
    for (int j = 0; j < door->numVertices; ++j)
        pIndoor->vertices[door->pVertexIDs[j]] = door->direction * distance + door->offsets[j];

    for (int j = 0; j < door->numFaces; ++j) {
        BLVFace* face = &pIndoor->faces[door->pFaceIDs[j]];
        const Vec3f& facePoint = pIndoor->vertices[face->vertexIds[0]];
        face->facePlane.dist = -dot(facePoint, face->facePlane.normal);
        face->zCalc.init(face->facePlane);

        auto [u, v] = face->textureUV();
        face->textureDeltaU = 0;
        face->textureDeltaV = 0;

        float minU = std::numeric_limits<float>::infinity();
        float minV = std::numeric_limits<float>::infinity();
        float maxU = -std::numeric_limits<float>::infinity();
        float maxV = -std::numeric_limits<float>::infinity();
        for (unsigned k = 0; k < face->vertexIds.size(); ++k) {
            Vec3f point = pIndoor->vertices[face->vertexIds[k]];
            float pointU = dot(point, u);
            float pointV = dot(point, v);
            minU = std::min(minU, pointU);
            minV = std::min(minV, pointV);
            maxU = std::max(maxU, pointU);
            maxV = std::max(maxV, pointV);
            face->textureUs[k] = pointU;
            face->textureVs[k] = pointV;
        }

        if (face->attributes & FACE_TexAlignLeft) {
            face->textureDeltaU -= minU;
        } else if (face->attributes & FACE_TexAlignRight) {
            face->textureDeltaU -= maxU + face->GetTexture()->width();
        }

        if (face->attributes & FACE_TexAlignDown) {
            face->textureDeltaV -= minV;
        } else if (face->attributes & FACE_TexAlignBottom) {
            face->textureDeltaV -= maxV + face->GetTexture()->height();
        }

        if (face->attributes & FACE_TexMoveByDoor) {
            float udot = dot(door->direction, u);
            float vdot = dot(door->direction, v);
            face->textureDeltaU = -udot * distance + door->pDeltaUs[j];
            face->textureDeltaV = -vdot * distance + door->pDeltaVs[j];
        }
    }
}

void switchDoorAnimation(unsigned int uDoorID, DoorAction action) {
    auto pos = std::ranges::find(pIndoor->doors, uDoorID, &BLVDoor::doorId);
    if (pos == pIndoor->doors.end()) {
        MM_ERROR("Unable to find Door ID: {}!", uDoorID);
        return;
    }

    BLVDoor& door = *pos;

    if (action == DOOR_ACTION_TRIGGER) {
        if (door.state == DOOR_OPENING || door.state == DOOR_CLOSING)
            return;

        door.timeSinceTriggered = 0_ticks;

        if (door.state == DOOR_CLOSED) {
            door.state = DOOR_OPENING;
        } else {
            assert(door.state == DOOR_OPEN);
            door.state = DOOR_CLOSING;
        }
    } else if (action == DOOR_ACTION_OPEN) {
        if (door.state == DOOR_OPEN || door.state == DOOR_OPENING)
            return;

        if (door.state == DOOR_CLOSED) {
            door.timeSinceTriggered = 0_ticks;
        } else {
            assert(door.state == DOOR_CLOSING);
            int totalTimeMs = 1000 * door.moveLength / door.openSpeed;
            int timeLeftMs = door.timeSinceTriggered.realtimeMilliseconds() * door.closeSpeed / door.openSpeed;
            door.timeSinceTriggered = Duration::fromRealtimeMilliseconds(totalTimeMs - timeLeftMs);
        }
        door.state = DOOR_OPENING;
    } else if (action == DOOR_ACTION_CLOSE) {
        if (door.state == DOOR_CLOSED || door.state == DOOR_CLOSING)
            return;

        if (door.state == DOOR_OPEN) {
            door.timeSinceTriggered = 0_ticks;
        } else {
            assert(door.state == DOOR_OPENING);
            int totalTimeMs = 1000 * door.moveLength / door.closeSpeed;
            int timeLeftMs = door.timeSinceTriggered.realtimeMilliseconds() * door.openSpeed / door.closeSpeed;
            door.timeSinceTriggered = Duration::fromRealtimeMilliseconds(totalTimeMs - timeLeftMs);
        }
        door.state = DOOR_CLOSING;
    }
}

//----- (0046F90C) --------------------------------------------------------
void BLV_UpdateActors() {
    if (engine->config->debug.NoActors.value())
        return;

    for (Actor &actor : pActors) {
        if (actor.aiState == Removed || actor.aiState == Disabled || actor.aiState == Materializing || actor.moveSpeed == 0)
            continue;

        int uFaceID;
        float floorZ = GetIndoorFloorZ(actor.pos + Vec3f(0, 0, actor.radius), &actor.sectorId, &uFaceID);

        if (actor.sectorId == 0 || floorZ <= -30000 || uFaceID == -1) {
            // TODO(pskelton): asserts trips on test 416 with Dragons OOB - consider running actor check on file load
            // to correct positions so this assert can be reinstated.
            //assert(false);  // level built with errors
            continue;
        }

        bool isFlying = actor.monsterInfo.flying;
        if (!actor.CanAct())
            isFlying = false;

        bool isAboveGround = actor.pos.z > floorZ + 1;

        // make bloodsplat when the ground is hit
        if (!actor.donebloodsplat) {
            if (actor.aiState == Dead || actor.aiState == Dying) {
                if (actor.pos.z < floorZ + 30) { // 30 to provide small error / rounding factor
                    if (pMonsterStats->infos[actor.monsterInfo.id].bloodSplatOnDeath) {
                        if (engine->config->graphics.BloodSplats.value()) {
                            float splatRadius = actor.radius * engine->config->graphics.BloodSplatsMultiplier.value();
                            EngineIocContainer::ResolveDecalBuilder()->AddBloodsplat(Vec3f(actor.pos.x, actor.pos.y, floorZ + 30), colorTable.Red, splatRadius);
                        }
                        actor.donebloodsplat = true;
                    }
                }
            }
        }

        if (actor.currentActionAnimation == ANIM_Walking) {  // actor is moving
            int moveSpeed = actor.moveSpeed;

            if (actor.buffs[ACTOR_BUFF_SLOWED].Active()) {
                if (actor.buffs[ACTOR_BUFF_SLOWED].power) {
                    moveSpeed = actor.moveSpeed / actor.buffs[ACTOR_BUFF_SLOWED].power;
                } else {
                    moveSpeed = actor.moveSpeed / 2;
                }
            }

            if (actor.aiState == Pursuing || actor.aiState == Fleeing)
                moveSpeed *= 2;

            if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_WAIT)
                moveSpeed = moveSpeed * debug_turn_based_monster_movespeed_mul;

            if (moveSpeed > 1000)
                moveSpeed = 1000;

            actor.velocity.x = TrigLUT.cos(actor.yawAngle) * moveSpeed;
            actor.velocity.y = TrigLUT.sin(actor.yawAngle) * moveSpeed;
            if (isFlying)
                actor.velocity.z = TrigLUT.sin(actor.pitchAngle) * moveSpeed;
        } else {
            // actor is not moving
            // fixpoint(55000) = 0.83923339843, appears to be velocity decay.
            actor.velocity.x *= 0.83923339843f;
            actor.velocity.y *= 0.83923339843f;
            if (isFlying)
                actor.velocity.z *= 0.83923339843f;
        }

        // TODO(pskelton): why 8? doesnt match party
        if (!isFlying)
            actor.velocity.z += -8 * gameTimer->dt().ticks() * GetGravityStrength();

        if (actor.velocity.xy().lengthSqr() < 400) {
            actor.velocity.x = 0;
            actor.velocity.y = 0;
            if ((pIndoor->faces[uFaceID].attributes & FACE_INDOOR_SKY) && actor.aiState == Dead)
                actor.aiState = Removed;
        }

        Vec3f oldPos = actor.pos;
        Vec3f savedSpeed = actor.velocity;

        actor.velocity.z = 0;
        ProcessActorCollisionsBLV(actor, isAboveGround, isFlying);

        if (actor.pos.z <= oldPos.z) {
            actor.velocity = Vec3f(0, 0, savedSpeed.z);
            ProcessActorCollisionsBLV(actor, isAboveGround, isFlying);
        }

        // update actor direction based on movement - better navigation if hit obstacle
        Vec3f travel = actor.pos - oldPos;
        if (travel.lengthSqr() > 128.f)
            actor.yawAngle = TrigLUT.atan2(travel.x, travel.y);

        // Update actor sector after movement
        actor.sectorId = pIndoor->GetSector(actor.pos);
    }
}

void loadAndPrepareBLV(MapId mapid, bool bLoading) {
    assert(gameType() == GAME_TYPE_MM8 || isMapIndoor(mapid)); // MM8 map ids are outside the MM7 ranges, see DoPrepareWorld.

    unsigned int respawn_interval;
    bool v28;
    bool alertStatus;
    bool indoor_was_respawned = true;
    std::string mapFilename;

    pGameLoadingUI_ProgressBar->Reset(8);
    uCurrentlyLoadedLevelType = LEVEL_INDOOR;
    pBLVRenderParams->uPartySectorID = 0;
    pBLVRenderParams->uPartyEyeSectorID = 0;
    pBspRenderer->Clear();

    engine->SetUnderwater(isMapUnderwater(mapid));

    pParty->_delayedReactionTimer = 0_ticks;

    mapFilename = pMapTable->pInfos[mapid].fileName;
    const MapData &mapData = pMapTable->pInfos[mapid];
    respawn_interval = pMapTable->pInfos[mapid].respawnIntervalDays;
    alertStatus = GetAlertStatus();


    pStationaryLightsStack->uNumLightsActive = 0;
    pIndoor->Load(mapFilename, pParty->GetPlayingTime().toDays() + 1, respawn_interval, &indoor_was_respawned);
    if (!(engineFlags & ENGINE_LOADING_SAVEGAME)) {
        Actor::InitializeActors();
        SpriteObject::InitializeSpriteObjects();
    }
    engineFlags &= ~ENGINE_LOADING_SAVEGAME;

    if (indoor_was_respawned) {
        for (const SpawnPoint &spawn : pIndoor->pSpawnPoints) {
            if (spawn.type == OBJECT_Actor) {
                SpawnEncounter(mapData, spawn);
            } else {
                SpawnRandomTreasure(mapData, spawn);
            }
        }
        RespawnGlobalDecorations();
    }

    BLV_InitialiseDoors();

    pGameLoadingUI_ProgressBar->Progress();
    decorationsWithSound.clear();

    int interactiveDecorationsNum = 0;
    for (unsigned i = 0; i < pLevelDecorations.size(); ++i) {
        const DecorationData *decoration = pDecorationTable->decoration(pLevelDecorations[i].uDecorationDescID);

        if (decoration->uSoundID != SOUND_Invalid)
            decorationsWithSound.push_back(i);

        if (!(pLevelDecorations[i].uFlags & LEVEL_DECORATION_INVISIBLE)) {
            if (!decoration->dontDraw()) {
                if (decoration->uLightRadius) {
                    Color color = render->config->graphics.ColoredLights.value() ? decoration->uColoredLight : colorTable.White;
                    Vec3f lightPos = pLevelDecorations[i].vPosition + Vec3f(0, 0, decoration->uDecorationHeight);
                    // TODO(captainurist): take the sector from the decoration, `GetSector` reads floors that doors
                    //                     move. A few decorations that add a light are in no sector's `decorationIds`,
                    //                     like one torch each in MM7's d09, d19 and d32, and need a fallback.
                    // In MM8 the raised position can sit above a low room's ceiling, outside every sector's bounds.
                    int lightSectorId = pIndoor->GetSector(gameType() == GAME_TYPE_MM8 ? pLevelDecorations[i].vPosition : lightPos);
                    pStationaryLightsStack->AddLight(lightPos, lightSectorId, decoration->uLightRadius, color, _4E94D0_light_type);
                }
            }
        }

        if (!pLevelDecorations[i].uEventID) {
            if (pLevelDecorations[i].IsInteractive()) {
                if (interactiveDecorationsNum < 124) {
                    pLevelDecorations[i].eventVarId = interactiveDecorationsNum;
                    if (!engine->_persistentVariables.decorVars[interactiveDecorationsNum])
                        pLevelDecorations[i].uFlags |= LEVEL_DECORATION_INVISIBLE;
                    interactiveDecorationsNum++;
                }
            }
        }
    }

    pGameLoadingUI_ProgressBar->Progress();

    arrangeSpriteObjects();

    // INDOOR initialize actors
    alertStatus = false; // TODO(captainurist): Vanilla MM7 keeps the alert status read above.

    for (Actor &actor : pActors) {
        if (actor.attributes & ACTOR_UNKNOW7) {
            v28 = !alertStatus;
        } else {
            v28 = alertStatus;
        }

        if (!v28) {
            actor.PrepareSprites(0);
            actor.monsterInfo.hostilityType = HOSTILITY_FRIENDLY;
            if (actor.monsterInfo.field_3E != 11 &&
                actor.monsterInfo.field_3E != 19 &&
                (!actor.hp || !actor.monsterInfo.hp)) {
                actor.monsterInfo.field_3E = 5;
                actor.UpdateAnimation();
            }
        } else {
            actor.monsterInfo.field_3E = 19;
            actor.attributes |= ACTOR_UNKNOW11;
        }
    }

    pGameLoadingUI_ProgressBar->Progress();

    // Party to start position
    if (!bLoading) {
        pParty->_viewPitch = 0;
        pParty->_viewYaw = 0;
        pParty->pos = Vec3f();
        pParty->velocity = Vec3f();
        pParty->uFallStartZ = 0;
        if (std::optional<PartyPlacement> placement = engine->_pendingTransition->resolvePlacement())
            placeParty(*placement);
        pBLVRenderParams->Reset();
    }
    viewparams->_443365();
    PlayLevelMusic();

    // Active character speaks.
    if (!bLoading && indoor_was_respawned) {
        int id = pParty->getRandomActiveCharacterId(vrng);

        if (id != -1)
            pParty->setDelayedReaction(SPEECH_ENTER_DUNGEON, id);
    }
}

//----- (0046CEC3) --------------------------------------------------------
float BLV_GetFloorLevel(const Vec3f &pos, int uSectorID, int *pFaceID) {
    // stores faces and floor z levels
    int FacesFound = 0;
    float blv_floor_z[5] = { 0 };
    int blv_floor_id[5] = { 0 };

    BLVSector *pSector = &pIndoor->sectors[uSectorID];

    // loop over all floor faces
    for (uint16_t floorId : pSector->floorIds) {
        if (FacesFound >= 5)
            break;

        BLVFace *pFloor = &pIndoor->faces[floorId];
        if (pFloor->Ethereal())
            continue;

        if (!pFloor->Contains(pos, MODEL_INDOOR, engine->config->debug.FloorChecksEps.value(), FACE_XY_PLANE))
            continue;

        // TODO: Does POLYGON_Ceiling really belong here?
        // Returned z is then used like this in UpdateActors_BLV:
        //
        // if (actor.z <= z) {
        //     actor.z = z + 1;
        //
        // And if this z is ceiling z, then this will place the actor above the ceiling.
        float z_calc;
        if (pFloor->polygonType == POLYGON_Floor || pFloor->polygonType == POLYGON_Ceiling) {
            z_calc = pIndoor->vertices[pFloor->vertexIds[0]].z; // POLYGON_Floor has normal (0,0,1)
        } else {
            z_calc = pFloor->zCalc.calculate(pos.x, pos.y);
        }

        blv_floor_z[FacesFound] = z_calc;
        blv_floor_id[FacesFound] = floorId;
        FacesFound++;
    }

    // as above but for sector portal faces
    if (pSector->flags & SECTOR_HAS_PORTALS) {
        for (uint16_t portalId : pSector->portalIds) {
            if (FacesFound >= 5) break;

            BLVFace *portal = &pIndoor->faces[portalId];
            if (portal->polygonType != POLYGON_Floor)
                continue;

            if (!portal->Contains(pos, MODEL_INDOOR, engine->config->debug.FloorChecksEps.value(), FACE_XY_PLANE))
                continue;

            blv_floor_z[FacesFound] = -29000; // moving vertically through portal
            blv_floor_id[FacesFound] = portalId;
            FacesFound++;
        }
    }

    // one face found
    if (FacesFound == 1) {
        if (pFaceID)
            *pFaceID = blv_floor_id[0];
        return blv_floor_z[0];
    }

    // no face found - probably wrong sector supplied
    if (!FacesFound) {
        MM_TRACE("Floorlvl fail: {} {} {}", pos.x, pos.y, pos.z);

        if (pFaceID)
            *pFaceID = -1;
        return -30000;
    }

    // multiple faces found - pick nearest
    float result = blv_floor_z[0];
    int faceId = blv_floor_id[0];
    for (unsigned i = 1; i < FacesFound; ++i) {
        float v38 = blv_floor_z[i];

        if (std::abs(pos.z - v38) <= std::abs(pos.z - result)) {
            result = blv_floor_z[i];
            faceId = blv_floor_id[i];
        }
    }

    // A floor further above the actor than it can step up is unreachable (CollideIndoorWithGeometry rejects
    // the move with its `> 128` cap), so when a floor at or below that reach exists it wins. d22's star alcove is
    // floorless: the star top 383 above beat the chamber floor 513 below and walled the party out.
    constexpr float maxStepUp = 128.0f;
    if (gameType() == GAME_TYPE_MM8 && result > pos.z + maxStepUp) {
        float best = -20000; // above the -29000 portal sentinel, so only real floors qualify
        int bestId = -1;
        for (int i = 0; i < FacesFound; ++i) {
            if (blv_floor_z[i] <= pos.z + maxStepUp && blv_floor_z[i] > best) {
                best = blv_floor_z[i];
                bestId = blv_floor_id[i];
            }
        }
        if (bestId != -1) {
            result = best;
            faceId = bestId;
        }
    }

    if (pFaceID)
        *pFaceID = faceId;
    return result;
}

//----- (0043FA33) --------------------------------------------------------
void IndoorLocation::PrepareDecorationsRenderList_BLV(unsigned int uDecorationID, int uSectorID) {
    unsigned int v8;
    int v9;
    int v10;
    SpriteFrame *v11;
    BillboardFlags v30;

    if (pLevelDecorations[uDecorationID].uFlags & LEVEL_DECORATION_INVISIBLE)
        return;

    const DecorationData *decoration = pDecorationTable->decoration(pLevelDecorations[uDecorationID].uDecorationDescID);

    if (decoration->uFlags & DECORATION_DATA_EMITS_FIRE) {
        spell_fx_renderer->addFireParticle(pLevelDecorations[uDecorationID].vPosition); // Fire, like at the Pit's tavern.
        return;
    }

    if (decoration->uFlags & DECORATION_DATA_DONT_DRAW)
        return;

    v8 = pLevelDecorations[uDecorationID]._yawAngle +
         ((signed int)TrigLUT.uIntegerPi >> 3) - TrigLUT.atan2(pLevelDecorations[uDecorationID].vPosition.x - pCamera3D->vCameraPos.x,
                                                               pLevelDecorations[uDecorationID].vPosition.y - pCamera3D->vCameraPos.y);
    v9 = ((signed int)(TrigLUT.uIntegerPi + v8) >> 8) & 7;
    Duration v37 = gameTimer->time();
    if (pParty->bTurnBasedModeOn) v37 = animTimer->time();
    v10 = std::abs(pLevelDecorations[uDecorationID].vPosition.x +
              pLevelDecorations[uDecorationID].vPosition.y);
    v11 = pSpriteFrameTable->GetFrame(decoration->uSpriteID, v37 + Duration::fromTicks(v10));

    // error catching
    // MM8's `ddeclist.bin` (286 entries) doesn't catalogue every decoration internal name referenced by
    // its indoor `.blv` dungeons, e.g. "torch01" resolves to no decoration. Skip drawing it.
    if (v11->spriteName == "null") {
        MM_WARNING("Decoration #{} has no sprite (decDescId={}), skipping.", uDecorationID, std::to_underlying(pLevelDecorations[uDecorationID].uDecorationDescID));
        return;
    }

    v30 = billboardFlagsForSprite(v11->flags, v9);

    render->AddBillboardIfVisible(v11->sprites[v9], v11->paletteId, pLevelDecorations[uDecorationID].vPosition, {v11->scale, v11->scale}, v30, Pid(OBJECT_Decoration, uDecorationID), uSectorID);
}

//----- (00407A1C) --------------------------------------------------------
bool Check_LineOfSight(const Vec3f &target, const Vec3f &from) {  // target from - true on clear
    int AngleToTarget = TrigLUT.atan2(from.x - target.x, from.y - target.y);
    bool LOS_Obscurred = false;
    bool LOS_Obscurred2 = false;
    bool LOS_ObscurredStr = false;

    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        // check straight point to point
        LOS_ObscurredStr = Check_LOS_Obscurred_Indoors(target, from);

        if (LOS_ObscurredStr) {
            // offset 32 to side and check LOS
            Vec3f targetmod = target + Vec3f::fromPolar(32, AngleToTarget + TrigLUT.uIntegerHalfPi, 0);
            Vec3f frommod = from + Vec3f::fromPolar(32, AngleToTarget + TrigLUT.uIntegerHalfPi, 0);
            LOS_Obscurred2 = Check_LOS_Obscurred_Indoors(targetmod, frommod);

            if (LOS_Obscurred2) {
                // offset other side and repeat check
                targetmod = target + Vec3f::fromPolar(32, AngleToTarget - TrigLUT.uIntegerHalfPi, 0);
                frommod = from + Vec3f::fromPolar(32, AngleToTarget - TrigLUT.uIntegerHalfPi, 0);
                LOS_Obscurred = Check_LOS_Obscurred_Indoors(targetmod, frommod);
            }
        }
    } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        // TODO(pskelton): Need to add check against terrain
        // check straight point to point
        LOS_ObscurredStr = Check_LOS_Obscurred_Outdoors_Bmodels(target, from);

        if (LOS_ObscurredStr) {
            // offset 32 to side and check LOS
            Vec3f targetmod = target + Vec3f::fromPolar(32, AngleToTarget + TrigLUT.uIntegerHalfPi, 0);
            Vec3f frommod = from + Vec3f::fromPolar(32, AngleToTarget + TrigLUT.uIntegerHalfPi, 0);
            LOS_Obscurred2 = Check_LOS_Obscurred_Outdoors_Bmodels(targetmod, frommod);

            if (LOS_Obscurred2) {
                // offset other side and repeat check
                targetmod = target + Vec3f::fromPolar(32, AngleToTarget - TrigLUT.uIntegerHalfPi, 0);
                frommod = from + Vec3f::fromPolar(32, AngleToTarget - TrigLUT.uIntegerHalfPi, 0);
                LOS_Obscurred = Check_LOS_Obscurred_Outdoors_Bmodels(targetmod, frommod);
            }
        }
    }

    bool result = !LOS_Obscurred2 || !LOS_Obscurred || !LOS_ObscurredStr;
    return result;  // true if LOS clear
}

bool Check_LOS_Obscurred_Indoors(const Vec3f &target, const Vec3f &from) {  // true if obscurred
    Vec3f dir = from - target;
    float dist = dir.length();
    dir.normalize();

    BBoxf bbox = BBoxf::forPoints(from, target);

    for (int sectargetrflip = 0; sectargetrflip < 2; sectargetrflip++) {
        int SectargetrID = 0;
        if (sectargetrflip) {
            SectargetrID = pIndoor->GetSector(target);
        } else {
            SectargetrID = pIndoor->GetSector(from);
        }

        // loop over sector faces
        const BLVSector &sector = pIndoor->sectors[SectargetrID];
        for (uint16_t faceId : sector.faceIds) {
            BLVFace *face = &pIndoor->faces[faceId];
            if (face->isPortal() || face->Ethereal())
                continue;

            // dot product
            float dirDotNormal = dot(dir, face->facePlane.normal);
            bool FaceIsParallel = fuzzyIsNull(dirDotNormal);
            if (FaceIsParallel)
                continue;

            // skip further checks
            if (!bbox.intersects(face->boundingBox))
                continue;

            float NegFacePlaceDist = -face->facePlane.signedDistanceTo(target);
            // are we on same side of plane
            if (dirDotNormal <= 0) {
                if (NegFacePlaceDist > 0)
                    continue;
            } else {
                if (NegFacePlaceDist < 0)
                    continue;
            }

            // TODO(captainurist): what's going on in this check?
            if (std::abs(NegFacePlaceDist) / 16384.0f <= std::abs(dirDotNormal)) {
                float IntersectionDist = NegFacePlaceDist / dirDotNormal;
                // less than zero means intersection is behind target point
                // greater than dist means intersection is behind the caster
                if (IntersectionDist >= 0.0 && IntersectionDist <= dist) {
                    Vec3f pos = target + (IntersectionDist * dir);
                    if (face->Contains(pos, MODEL_INDOOR))
                        return true;
                }
            }
        }
    }

    return false;
}

bool Check_LOS_Obscurred_Outdoors_Bmodels(const Vec3f &target, const Vec3f &from) {  // true is obscurred
    Vec3f dir = from - target;
    float dist = dir.length();
    dir.normalize();

    BBoxf bbox = BBoxf::forPoints(from, target);

    for (BSPModel &model : pOutdoor->pBModels) {
        if (CalcDistPointToLine(target.x, target.y, from.x, from.y, model.position.x, model.position.y) <= model.boundingRadius + 128) {
            for (int faceId : model.faces) {
                BLVFace &face = pOutdoor->faces[faceId];
                if (face.Ethereal()) continue;

                float dirDotNormal = dot(dir, face.facePlane.normal);
                bool FaceIsParallel = fuzzyIsNull(dirDotNormal);
                if (FaceIsParallel)
                    continue;

                // bounds check
                if (!bbox.intersects(face.boundingBox))
                    continue;

                // point target plane distacne
                float NegFacePlaceDist = -face.facePlane.signedDistanceTo(target);

                // are we on same side of plane
                if (dirDotNormal <= 0) {
                    // angle obtuse - is target underneath plane
                    if (NegFacePlaceDist > 0)
                        continue;  // can never hit
                } else {
                    // angle acute - is target above plane
                    if (NegFacePlaceDist < 0)
                        continue;  // can never hit
                }

                if (std::abs(NegFacePlaceDist) / 16384.0f <= std::abs(dirDotNormal)) {
                    // calc how far along line interesction is
                    float IntersectionDist = NegFacePlaceDist /  dirDotNormal;
                    // less than zero means intersection is behind target point
                    // greater than dist means intersection is behind the caster
                    if (IntersectionDist >= 0.0 && IntersectionDist <= dist) {
                        Vec3f pos = target + IntersectionDist * dir;
                        if (face.Contains(pos, model.index))
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

//----- (0046BDF1) --------------------------------------------------------
void BLV_UpdateUserInputAndOther() {
    BLV_ProcessPartyActions();
    BLV_UpdateActors();
    BLV_UpdateDoors();
}

// True iff a BLVDoor moves faceId.
static bool BLV_FaceBelongsToDoor(int faceId) {
    if (faceId < 0 || !pIndoor)
        return false;
    for (const BLVDoor &door : pIndoor->doors)
        for (int j = 0; j < door.numFaces; j++)
            if (door.pFaceIDs[j] == faceId)
                return true;
    return false;
}

//----- (00472866) --------------------------------------------------------
void BLV_ProcessPartyActions() {  // could this be combined with odm process actions?
    int faceEvent = 0;
    Pid faceEventPid;

    bool party_running_flag = false;
    bool party_walking_flag = false;
    bool not_high_fall = false;
    bool on_water = false;
    bool bFeatherFall;

    int faceId = -1;
    float floorZ = GetIndoorFloorZ(pParty->pos + Vec3f(0, 0, pParty->radius), &pBLVRenderParams->uPartySectorID, &faceId);

    pParty->bFlying = false; // disable flight indoors

    if (floorZ == -30000 || faceId == -1) {
        floorZ = GetApproximateIndoorFloorZ(pParty->pos + Vec3f(0, 0, pParty->radius), &pBLVRenderParams->uPartySectorID, &faceId);
        if (floorZ == -30000 || faceId == -1) {
            assert(false);  // level built with errors
            return;
        }
    }

    // uFallStartZ only carries a Z value, so the fall's origin is tracked here for the log line. The origin is
    // unknown when something else (a teleport, a save load) has overwritten uFallStartZ since the last tick.
    // A dry run (partyMotionDryRun) restores uFallStartZ afterwards but not this file-local state, so it must not touch it.
    bool isLive = !partyMotionDryRun();
    static int s_trackedFallStartZ = std::numeric_limits<int>::min();
    static Vec3f s_lastGroundedPos;
    static int s_lastGroundedFaceId = -1;
    static int s_lastGroundedSector = -1;
    static bool s_lastGroundedKnown = false;
    bool fallOriginKnown = s_lastGroundedKnown && pParty->uFallStartZ == s_trackedFallStartZ;

    int fall_start;
    if (pParty->FeatherFallActive() || pParty->wearsItem(ITEM_ARTIFACT_LADYS_ESCORT)
        || pParty->uFlags & (PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING)) {
        fall_start = floorZ;
        bFeatherFall = true;
        pParty->uFallStartZ = floorZ;
        if (isLive) {
            s_lastGroundedPos = Vec3f(pParty->pos.x, pParty->pos.y, floorZ);
            s_lastGroundedFaceId = faceId;
            s_lastGroundedSector = pBLVRenderParams->uPartySectorID;
            s_trackedFallStartZ = pParty->uFallStartZ;
            s_lastGroundedKnown = true;
        }
    } else {
        bFeatherFall = false;
        fall_start = pParty->uFallStartZ;
    }

    if (fall_start - pParty->pos.z > 512 && !bFeatherFall && pParty->pos.z <= floorZ + 1) {  // fall damage
        if (pParty->uFlags & (PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING)) {
            // flying was previously used to prevent fall damage from jump spell
            pParty->uFlags &= ~(PARTY_FLAG_LANDING | PARTY_FLAG_JUMPING);
        } else if (!engine->config->gameplay.NoIndoorFallDamage.value()) {
            int distance = pParty->uFallStartZ - pParty->pos.z;
            int hpBefore = 0;
            if (isLive) {
                for (int i = 0; i < pParty->activeCharacterCount(); i++)
                    hpBefore += pParty->pCharacters[i].GetHealth();
            }
            bool originIsDoor = fallOriginKnown && BLV_FaceBelongsToDoor(s_lastGroundedFaceId);
            bool landingIsDoor = BLV_FaceBelongsToDoor(faceId);
            partyMotionFallDamage(distance);
            if (isLive) {
                int hpAfter = 0;
                for (int i = 0; i < pParty->activeCharacterCount(); i++)
                    hpAfter += pParty->pCharacters[i].GetHealth();
                MM_INFO("[FallEvent] origin_known={} origin_pos=({:.0f},{:.0f},{:.0f}) origin_face={} "
                             "origin_sector={} origin_is_door={} fall_start_z={} landing_pos=({:.0f},{:.0f},{:.0f}) "
                             "floor_z={:.0f} landing_face={} landing_sector={} landing_is_door={} distance={} "
                             "hp_before={} hp_after={} hp_delta={}",
                             fallOriginKnown, s_lastGroundedPos.x, s_lastGroundedPos.y, s_lastGroundedPos.z,
                             s_lastGroundedFaceId, s_lastGroundedSector, originIsDoor, pParty->uFallStartZ,
                             pParty->pos.x, pParty->pos.y, pParty->pos.z, floorZ, faceId,
                             pBLVRenderParams->uPartySectorID, landingIsDoor, distance, hpBefore, hpAfter,
                             hpBefore - hpAfter);
            }
        }
    }

    bool isAboveGround = pParty->pos.z > floorZ + 1;

    if (!isAboveGround) {
        pParty->uFallStartZ = pParty->pos.z;
        if (isLive) {
            s_lastGroundedPos = pParty->pos;
            s_lastGroundedFaceId = faceId;
            s_lastGroundedSector = pBLVRenderParams->uPartySectorID;
            s_trackedFallStartZ = pParty->uFallStartZ;
            s_lastGroundedKnown = true;
        }
    } else if (pParty->pos.z <= floorZ + 32) {
        not_high_fall = true;
    }

    const bool floorFaceKnown = pParty->floor_face_id != -1;

    // not hovering & stepped onto a new face => activate potential pressure plate, unless levitating.
    if (!isAboveGround && !pParty->LevitateActive() && pParty->floor_face_id != -1 && pParty->floor_face_id != faceId &&
        (pIndoor->faces[faceId].attributes & FACE_PRESSURE_PLATE)) {
        faceEvent = pIndoor->faces[faceId].eventId;
        faceEventPid = Pid::face(faceId);
    }

    if (!isAboveGround)
        pParty->floor_face_id = faceId;

    // party is on water?
    if (pIndoor->faces[faceId].isFluid())
        on_water = true;

    // Calculate rotation in ticks (1024 ticks per 180 degree).
    // TODO(captainurist): #time think about a better way to write this formula.
    int rotation =
        gameTimer->dt().ticks() * pParty->_yawRotationSpeed * TrigLUT.uIntegerPi / 180 / Duration::TICKS_PER_REALTIME_SECOND;

    pParty->velocity = Vec3f(0, 0, pParty->velocity.z);

    while (pPartyActionQueue->uNumActions) {
        switch (pPartyActionQueue->Next()) {
            case PARTY_TurnLeft:
                if (engine->config->settings.TurnSpeed.value() > 0) {
                    pParty->_viewYaw = TrigLUT.uDoublePiMask & (pParty->_viewYaw + (int) engine->config->settings.TurnSpeed.value());
                } else {
                    pParty->_viewYaw = TrigLUT.uDoublePiMask & (pParty->_viewYaw + static_cast<int>(rotation * fTurnSpeedMultiplier));
                }
                break;
            case PARTY_TurnRight:
                if (engine->config->settings.TurnSpeed.value() > 0) {
                    pParty->_viewYaw = TrigLUT.uDoublePiMask & (pParty->_viewYaw - (int) engine->config->settings.TurnSpeed.value());
                } else {
                    pParty->_viewYaw = TrigLUT.uDoublePiMask & (pParty->_viewYaw - static_cast<int>(rotation * fTurnSpeedMultiplier));
                }
                break;

            case PARTY_FastTurnLeft:
                if (engine->config->settings.TurnSpeed.value() > 0) {
                    pParty->_viewYaw = TrigLUT.uDoublePiMask & (pParty->_viewYaw + (int) engine->config->settings.TurnSpeed.value());
                } else {
                    pParty->_viewYaw = TrigLUT.uDoublePiMask & (pParty->_viewYaw + static_cast<int>(2.0f * rotation * fTurnSpeedMultiplier));
                }
                break;

            case PARTY_FastTurnRight:
                if (engine->config->settings.TurnSpeed.value() > 0) {
                    pParty->_viewYaw = TrigLUT.uDoublePiMask & (pParty->_viewYaw - (int) engine->config->settings.TurnSpeed.value());
                } else {
                    pParty->_viewYaw = TrigLUT.uDoublePiMask & (pParty->_viewYaw - static_cast<int>(2.0f * rotation * fTurnSpeedMultiplier));
                }
                break;

            case PARTY_StrafeLeft:
                pParty->velocity.x -= TrigLUT.sin(pParty->_viewYaw) * pParty->walkSpeed * fWalkSpeedMultiplier / 2;
                pParty->velocity.y += TrigLUT.cos(pParty->_viewYaw) * pParty->walkSpeed * fWalkSpeedMultiplier / 2;
                party_walking_flag = true;
                break;

            case PARTY_StrafeRight:
                pParty->velocity.y -= TrigLUT.cos(pParty->_viewYaw) * pParty->walkSpeed * fWalkSpeedMultiplier / 2;
                pParty->velocity.x += TrigLUT.sin(pParty->_viewYaw) * pParty->walkSpeed * fWalkSpeedMultiplier / 2;
                party_walking_flag = true;
                break;

            case PARTY_WalkForward:
                pParty->velocity.x += TrigLUT.cos(pParty->_viewYaw) * pParty->walkSpeed * fWalkSpeedMultiplier;
                pParty->velocity.y += TrigLUT.sin(pParty->_viewYaw) * pParty->walkSpeed * fWalkSpeedMultiplier;
                party_walking_flag = true;
                break;

            case PARTY_WalkBackward:
                pParty->velocity.x -= TrigLUT.cos(pParty->_viewYaw) * pParty->walkSpeed * fBackwardWalkSpeedMultiplier;
                pParty->velocity.y -= TrigLUT.sin(pParty->_viewYaw) * pParty->walkSpeed * fBackwardWalkSpeedMultiplier;
                party_walking_flag = true;
                break;

            case PARTY_RunForward:
                pParty->velocity.x += TrigLUT.cos(pParty->_viewYaw) * 2 * pParty->walkSpeed * fWalkSpeedMultiplier;
                pParty->velocity.y += TrigLUT.sin(pParty->_viewYaw) * 2 * pParty->walkSpeed * fWalkSpeedMultiplier;
                party_running_flag = true;
                break;

            case PARTY_RunBackward:
                pParty->velocity.x -= TrigLUT.cos(pParty->_viewYaw) * pParty->walkSpeed * fBackwardWalkSpeedMultiplier;
                pParty->velocity.y -= TrigLUT.sin(pParty->_viewYaw) * pParty->walkSpeed * fBackwardWalkSpeedMultiplier;
                party_walking_flag = true;
                break;

            case PARTY_LookUp:
                pParty->_viewPitch += engine->config->settings.VerticalTurnSpeed.value();
                if (pParty->_viewPitch > 128)
                    pParty->_viewPitch = 128;
                if (pParty->hasActiveCharacter())
                    pParty->activeCharacter().playReaction(SPEECH_LOOK_UP);
                break;

            case PARTY_LookDown:
                pParty->_viewPitch -= engine->config->settings.VerticalTurnSpeed.value();
                if (pParty->_viewPitch < -128)
                    pParty->_viewPitch = -128;
                if (pParty->hasActiveCharacter())
                    pParty->activeCharacter().playReaction(SPEECH_LOOK_DOWN);
                break;

            case PARTY_CenterView:
                pParty->_viewPitch = 0;
                break;

            case PARTY_Jump:
                if ((!isAboveGround || pParty->pos.z <= floorZ + 6 && pParty->velocity.z <= 0) && pParty->jump_strength) {
                    isAboveGround = true;
                    pParty->velocity.z += pParty->jump_strength * 96;
                }
                break;
            default:
                break;
        }
    }

    pParty->velocity.z += -2.0f * gameTimer->dt().ticks() * GetGravityStrength();

    if (isAboveGround) {
        if (pParty->velocity.z < -500 && !bFeatherFall && pParty->pos.z - floorZ > 1000)
            partyMotionFallingScream();
    }

    if (!isAboveGround || pParty->velocity.z > 0)
        pParty->uFallStartZ = pParty->pos.z;

    // If party movement delta is lower then this number then the party remains stationary.
    int64_t elapsed_time_bounded = std::min(gameTimer->dt().ticks(), static_cast<std::int64_t>(10000));
    int min_party_move_delta_sqr = 400 * elapsed_time_bounded * elapsed_time_bounded / 8;

    if (pParty->velocity.xy().lengthSqr() < min_party_move_delta_sqr) {
        pParty->velocity.x = 0;
        pParty->velocity.y = 0;
    }

    Vec3f oldPos = pParty->pos;
    Vec3f savedspeed = pParty->velocity;

    int faceEvent2 = 0; // dont overwrite faceEvent
    int faceEvent2FaceId = -1;
    // horizontal
    pParty->velocity.z = 0;
    ProcessPartyCollisionsBLV(pBLVRenderParams->uPartySectorID, min_party_move_delta_sqr, &faceId, &faceEvent2, &faceEvent2FaceId);
    collision_state.horizontalPid = collision_state.pid;
    // vertical -  only when horizonal motion hasnt caused height gain
    if (pParty->pos.z <= oldPos.z) {
        pParty->velocity = Vec3f(0, 0, savedspeed.z);
        ProcessPartyCollisionsBLV(pBLVRenderParams->uPartySectorID, min_party_move_delta_sqr, &faceId, &faceEvent2, &faceEvent2FaceId);
    }

    // A pressure plate on a slope too steep to stand on fires when the party walks into it, like one it steps on. The Earth
    // Lord's prison pit (d39) is walled by such slopes, and they send the party back to the entrance. A lift's own faces are
    // left out: the car settling onto the party would restart it (#2244).
    if (gameType() == GAME_TYPE_MM8 && !faceEvent && faceEvent2 && faceEvent2FaceId >= 0 && floorFaceKnown && !pParty->LevitateActive() &&
        !BLV_FaceBelongsToDoor(faceEvent2FaceId)) {
        faceEvent = faceEvent2;
        faceEventPid = Pid::face(faceEvent2FaceId);
    }

    // walking / running sounds ------------------------
    if (engine->config->settings.WalkSound.value() && !partyMotionDryRun()) {
        bool canStartNewSound = !pAudioPlayer->isWalkingSoundPlays();

        // Start sound processing only when actual movement is performed to avoid stopping sounds on high FPS
        if (gameTimer->dt()) {
            // TODO(Nik-RE-dev): use calculated velocity of party and walk/run flags instead of delta
            int walkDelta = (oldPos - pParty->pos).length();

            if (walkDelta < 2) {
                // mute the walking sound when stopping
                pAudioPlayer->stopWalkingSounds();
            } else {
                // Delta limits for running/walking has been changed. Previously:
                // - for run limit was >= 16
                // - for walk limit was >= 8
                // - stop sound if delta < 8
                if (!isAboveGround || not_high_fall) {
                    SoundId sound = SOUND_Invalid;
                    if (party_running_flag) {
                        if (walkDelta >= 4) {
                            if (on_water) {
                                sound = SOUND_RunWaterIndoor;
                            } else if (pIndoor->faces[faceId].attributes & FACE_INDOOR_CARPET) {
                                sound = SOUND_RunCarpet;
                            } else {
                                // TODO(Nik-RE-dev): need to probe surface
                                sound = SOUND_RunWood;
                            }
                        }
                    } else if (party_walking_flag) {
                        if (walkDelta >= 2) {
                            if (on_water) {
                                sound = SOUND_WalkWaterIndoor;
                            } else if (pIndoor->faces[faceId].attributes & FACE_INDOOR_CARPET) {
                                sound = SOUND_WalkCarpet;
                            } else {
                                // TODO(Nik-RE-dev): need to probe surface
                                sound = SOUND_WalkWood;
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
    //-------------------------------------------------------------

    if (!isAboveGround || not_high_fall) {
        pParty->setAirborne(false);
    } else {
        pParty->setAirborne(true);
    }

    pParty->uFlags &= ~(PARTY_FLAG_BURNING | PARTY_FLAG_WATER_DAMAGE);

    if (faceId >= 0) // TODO(pskelton): investigate why this happens
        if (!isAboveGround && !pParty->LevitateActive() && pIndoor->faces[faceId].attributes & FACE_IsLava)
            pParty->uFlags |= PARTY_FLAG_BURNING;

    if (faceEvent)
        partyMotionFaceEvent(faceEvent, faceEventPid);
}

//----- (004088E9) --------------------------------------------------------
int CalcDistPointToLine(int x1, int y1, int x2, int y2, int x3, int y3) {
    // calculates distance from point x3y3 to line x1y1->x2y2

    signed int result;
    result = Vec2i(x2 - x1, y2 - y1).length();

    // orthogonal projection from line to point
    if (result)
        result = std::abs(((x2 - x1) * (y1 - y3) - (y2 - y1) * (x1 - x3)) / result);

    return result;
}

bool SpawnEncounterMonsters(const MapData &mapData, int encounterIndex) {
    bool failed_point = false;
    float angle_from_party;
    int dist_from_party;
    unsigned loop_cnt = 0;

    SpawnPoint enc_spawn_point;
    enc_spawn_point.type = OBJECT_Actor;
    enc_spawn_point.monsterIndex = encounterIndex + 1;

    // TODO(captainurist): Vanilla MM7 spawns nothing unless an actor on the map can act, not counting
    // `MONSTER_TYPE_PEASANT_DWARF_FEMALE_C`, `MONSTER_TYPE_PEASANT_DWARF_MALE_A` and
    // `MONSTER_TYPE_PEASANT_ELF_FEMALE_A`.

    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        int dist_y;
        int dist_x;
        bool nearModel = false;
        bool bInWater = false;
        int floorFaceId = -1;

        for (; loop_cnt < 100; ++loop_cnt) {
            dist_from_party = grng->random(1024) + 512;
            angle_from_party = (grng->random(TrigLUT.uIntegerDoublePi) * 2 * M_PI) / TrigLUT.uIntegerDoublePi;
            enc_spawn_point.position.x = pParty->pos.x + std::cos(angle_from_party) * dist_from_party;
            enc_spawn_point.position.y = pParty->pos.y + std::sin(angle_from_party) * dist_from_party;
            enc_spawn_point.position.z = pParty->pos.z;

            enc_spawn_point.position.z = ODM_GetFloorLevel(enc_spawn_point.position, &bInWater, &floorFaceId);

            for (BSPModel &model : pOutdoor->pBModels) {
                dist_y = enc_spawn_point.position.y - model.boundingCenter.y;
                dist_x = enc_spawn_point.position.x - model.boundingCenter.x;
                // TODO(captainurist): Outdoors, rest encounters spawn only near a model, is this a bug? Vanilla MM7 does the same.
                if (gameplayLength(Vec2i(dist_x, dist_y)) < model.boundingRadius + 256) {
                    nearModel = true;
                    break;
                }
            }

            if (nearModel)
                break;
        }
        failed_point = loop_cnt == 100;
    } else if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        int party_sectorID = pBLVRenderParams->uPartySectorID;
        int mon_sectorID;
        int indoor_floor_level;

        for (loop_cnt = 0; loop_cnt < 100; ++loop_cnt) {
            dist_from_party = grng->random(512) + 256;
            angle_from_party = (grng->random(TrigLUT.uIntegerDoublePi) * 2 * M_PI) / TrigLUT.uIntegerDoublePi;
            enc_spawn_point.position.x = pParty->pos.x + std::cos(angle_from_party) * dist_from_party;
            enc_spawn_point.position.y = pParty->pos.y + std::sin(angle_from_party) * dist_from_party;
            enc_spawn_point.position.z = pParty->pos.z;

            mon_sectorID = pIndoor->GetSector(enc_spawn_point.position);
            if (mon_sectorID == party_sectorID) {
                indoor_floor_level = BLV_GetFloorLevel(enc_spawn_point.position, mon_sectorID);
                enc_spawn_point.position.z = indoor_floor_level;
                if (indoor_floor_level != -30000 && std::abs(indoor_floor_level - pParty->pos.z) <= 1024)
                    break; // Spawn point is okay.
            }
        }
        failed_point = loop_cnt == 100;
    }

    if (failed_point)
        return false;

    SpawnEncounter(mapData, enc_spawn_point, -1, ACTOR_AGGRESSOR);
    return true;
}

//----- (00450521) --------------------------------------------------------
int DropTreasureAt(ItemTreasureLevel trs_level, RandomItemType trs_type, Vec3f pos, uint16_t facing) {
    SpriteObject a1;
    pItemTable->generateItem(trs_level, trs_type, &a1.containing_item);
    a1.spriteId = pItemTable->items[a1.containing_item.itemId].spriteId;
    a1.uObjectDescID = pObjectTable->ObjectIDByItemID(a1.spriteId);
    a1.vPosition = pos;
    a1.uFacing = facing;
    a1.uAttributes = 0;
    a1.uSectorID = pIndoor->GetSector(a1.vPosition);
    a1.timeSinceCreated = 0_ticks;
    return a1.Create(0, 0, 0, 0);
}

void SpawnRandomTreasure(const MapData &mapData, const SpawnPoint &spawn) {
    assert(spawn.type == OBJECT_Sprite);

    SpriteObject spawnedObject;
    spawnedObject.containing_item.Reset();

    int typeRandom = grng->random(100);
    ItemTreasureLevel levelRandom = grng->randomSample(RemapTreasureLevel(spawn.treasureLevel, mapData.mapTreasureLevel));
    if (levelRandom != ITEM_TREASURE_LEVEL_7) {
        // TODO(pskelton): configurable thresholds for treasure
        // [0, 20) -- nothing
        // [20, 60) -- gold
        // [60, 100) -- item

        if (typeRandom < 20)
            return;

        if (typeRandom >= 60) {
            DropTreasureAt(levelRandom, grng->randomSample(allSpawnableRandomItemTypes()), spawn.position, 0);
            return;
        }

        // TODO(captainurist): Like vanilla MM7, rolls gold for the spawn point's level, not `levelRandom`. A level 7
        // spawn point that remaps below 7 asserts here, where vanilla spawns an object with no item.
        spawnedObject.containing_item.generateGold(spawn.treasureLevel);
        spawnedObject.spriteId = pItemTable->items[spawnedObject.containing_item.itemId].spriteId;
        spawnedObject.uObjectDescID = pObjectTable->ObjectIDByItemID(spawnedObject.spriteId);
    } else {
        if (!spawnedObject.containing_item.GenerateArtifact())
            return;

        spawnedObject.spriteId = pItemTable->items[spawnedObject.containing_item.itemId].spriteId;
        spawnedObject.uObjectDescID = pObjectTable->ObjectIDByItemID(spawnedObject.spriteId);
        spawnedObject.containing_item.Reset(); // TODO(captainurist): Leaves an object that looks like the artifact but holds no item. Vanilla MM7 does the same.
    }

    spawnedObject.uAttributes = 0;
    spawnedObject.uFacing = 0;
    spawnedObject.vPosition = spawn.position;
    spawnedObject.spell_skill = MASTERY_NONE;
    spawnedObject.spell_level = 0;
    spawnedObject.uSpellID = SPELL_NONE;
    spawnedObject.spell_target_pid = Pid();
    spawnedObject.spell_caster_pid = Pid();
    spawnedObject.timeSinceCreated = 0_ticks;
    spawnedObject.uSectorID = pIndoor->GetSector(spawn.position);
    spawnedObject.Create(0, 0, 0, 0);
}

//----- (0043F515) --------------------------------------------------------
void FindBillboardsLightLevels_BLV() {
    for (unsigned i = 0; i < uNumBillboardsToDraw; ++i) {
        if (pBillboardRenderList[i].flags & BILLBOARD_LIT ||
            uCurrentlyLoadedLevelType == LEVEL_INDOOR &&
                !pBillboardRenderList[i].uIndoorSectorID) {
            pBillboardRenderList[i].dimming_level = 0;
        } else {
            pBillboardRenderList[i].dimming_level =
                _43F55F_get_billboard_light_level(&pBillboardRenderList[i], -1);
        }
    }
}

float GetIndoorFloorZ(const Vec3f &pos, int *pSectorID, int *pFaceID) {
    if (*pSectorID != 0) {
        int result = BLV_GetFloorLevel(pos, *pSectorID, pFaceID);
        if (result != -30000 && result != -29000 && result <= pos.z + 50) {
            // The remembered sector is sticky and `CollideIndoorWithPortals` is disabled, so a level floor that
            // continues into the neighbouring sector is invisible while the remembered one has a floor far below the same
            // XY - d19's lift-top platform (sector 19 -> sector 10 at x=251, z 512) with sector 19's pit bottom (-864)
            // under it read as a 1375-unit drop. Only when the remembered floor is a long way below the feet and the
            // party is not already falling is the sector the position actually lies in asked, and only a floor right
            // under the feet (a step, not a floor passed on the way down) wins.
            if (seamFloorResolve() && gameType() == GAME_TYPE_MM8 && result < pos.z - 128 && !pParty->isAirborne()) {
                int sector = pIndoor->GetSector(pos);
                int faceId = -1;
                if (sector > 0 && sector != *pSectorID) {
                    float other = BLV_GetFloorLevel(pos, sector, &faceId);
                    if (other != -30000 && other != -29000 && other <= pos.z + 50 && other >= pos.z - 80) {
                        *pSectorID = sector;
                        if (pFaceID)
                            *pFaceID = faceId;
                        return other;
                    }
                }
            }
            return result;
        }
    }

    *pSectorID = pIndoor->GetSector(pos);
    if (*pSectorID == 0) {
        if (pFaceID)
            *pFaceID = -1;
        return -30000;
    }

    return BLV_GetFloorLevel(pos, *pSectorID, pFaceID);
}

//----- (0047272C) --------------------------------------------------------
float GetApproximateIndoorFloorZ(const Vec3f &pos, int *pSectorID, int *pFaceID) {
    std::array<Vec3f, 5> attempts = {{
        pos + Vec3f(-2, 0, 40),
        pos + Vec3f(2, 0, 40),
        pos + Vec3f(0, -2, 40),
        pos + Vec3f(0, 2, 40),
        pos + Vec3f(0, 0, 140)
    }};

    float result = -30000;
    for (const Vec3f &attempt : attempts) {
        *pSectorID = 0; // Make sure GetIndoorFloorZ recalculates sector id from provided coordinates.
        result = GetIndoorFloorZ(attempt, pSectorID, pFaceID);
        if (result != -30000)
            return result;
    }
    return result; // Return the last result anyway.
}

