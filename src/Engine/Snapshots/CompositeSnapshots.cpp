#include "CompositeSnapshots.h"

#include <string>
#include <algorithm>
#include <numeric>
#include <optional>
#include <filesystem>
#include <memory>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Graphics/Overlays.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/RosterTable.h"
#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/Data/TileEnumFunctions.h"
#include "Engine/Tables/TileTable.h"


#include "Library/Snapshots/CommonSnapshots.h"
#include "Library/Lod/LodWriter.h"
#include "Library/Lod/LodReader.h"
#include "Library/Lod/LodEnums.h"
#include "Library/Image/Pcx.h"

#include "Utility/Exception.h"
#include "Utility/Memory/MemSet.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/System/Fs.h"

#include "Engine/Graphics/Image.h"

template<class Face>
static void dropDuplicateFaceVertices(Face *face) {
    auto copyVertex = [&](int src, int dst) {
        face->vertexIds[dst] = face->vertexIds[src];
        face->textureUs[dst] = face->textureUs[src];
        face->textureVs[dst] = face->textureVs[src];
    };

    // First pass - collapse everything that doesn't wrap around.
    int writeIdx = 0;
    for (int readIdx = 0; readIdx < face->vertexIds.size(); readIdx++) {
        if (writeIdx > 0 && face->vertexIds[readIdx] == face->vertexIds[writeIdx - 1])
            continue; // AA -> A.
        if (writeIdx > 1 && face->vertexIds[readIdx] == face->vertexIds[writeIdx - 2]) {
            writeIdx--;
            continue; // ABA -> A.
        }
        if (readIdx != writeIdx)
            copyVertex(readIdx, writeIdx);
        writeIdx++;
    }

    // Second pass - collapse sequences that wrap around.
    int l = 0;
    int r = writeIdx - 1;
    while (l < r) {
        if (face->vertexIds[l] == face->vertexIds[r]) {
            r--; // A***A -> A***.
        } else if (r - l > 1 && face->vertexIds[l] == face->vertexIds[r - 1]) {
            r -= 2; // A***AB -> A***.
        } else if (r - l > 1 && face->vertexIds[l + 1] == face->vertexIds[r]) {
            l += 2; // BA***A -> ***A.
        } else {
            break; // No new sequences to collapse.
        }
    }

    // Final pass - shift if needed.
    if (l != 0) {
        for (int i = l; i <= r; i++)
            copyVertex(i, i - l);
    }

    const int numVertices = r - l + 1;

    face->vertexIds.resize(numVertices);
    face->textureUs.resize(numVertices);
    face->textureVs.resize(numVertices);
}

/**
 * @param face                          Face to compute the normal of.
 * @param vertices                      Vertex positions, indexed by `face.vertexIds`.
 * @return                              Unit normal of the face, or `std::nullopt` if the face has no area.
 */
template<class Face>
static std::optional<Vec3f> faceNormal(const Face &face, std::span<const Vec3f> vertices) {
    // Compute the normal from the first non-degenerate edge pair.
    Vec3f normal;
    for (int i = 0; i < face.vertexIds.size(); i++) {
        Vec3f dir1 = vertices[face.vertexIds[(i + 1) % face.vertexIds.size()]] - vertices[face.vertexIds[i]];
        Vec3f dir2 = vertices[face.vertexIds[(i + 2) % face.vertexIds.size()]] - vertices[face.vertexIds[(i + 1) % face.vertexIds.size()]];
        normal = cross(dir1, dir2);
        if (normal.lengthSqr() > 1e-12f)
            break;
    }

    if (normal.lengthSqr() <= 1e-12f)
        return std::nullopt;

    // TODO(captainurist): just use Newell's method for everything & retrace.
    // For non-planar polygons a single edge pair can give a wrong normal. Check against the Newell's method
    // normal (sum of all cross products) and use it instead if the two disagree.
    Vec3f sumNormal;
    for (int i = 0; i < face.vertexIds.size(); i++) {
        Vec3f dir1 = vertices[face.vertexIds[(i + 1) % face.vertexIds.size()]] - vertices[face.vertexIds[i]];
        Vec3f dir2 = vertices[face.vertexIds[(i + 2) % face.vertexIds.size()]] - vertices[face.vertexIds[(i + 1) % face.vertexIds.size()]];
        sumNormal += cross(dir1, dir2);
    }
    if (dot(normal, sumNormal) <= 0)
        normal = sumNormal;

    return normal / normal.length();
}

/**
 * Recomputes the plane of a face from its vertices, and collapses the face to two vertices if it has no area.
 *
 * @param face                          Face to repair.
 * @param vertices                      Vertex positions, indexed by `face->vertexIds`.
 * @param closedVertices                Vertex positions with every door closed, empty for outdoor models, which
 *                                      have no doors. A face with no area in `vertices` but some here is stretched
 *                                      by a door, and takes its normal from here instead of being collapsed.
 */
template<class Face>
static void repairFaceNormal(Face *face, std::span<const Vec3f> vertices, std::span<const Vec3f> closedVertices) {
    if (face->vertexIds.size() < 3)
        return;

    std::optional<Vec3f> normal = faceNormal(*face, vertices);
    if (!normal && !closedVertices.empty())
        normal = faceNormal(*face, closedVertices);

    if (!normal) {
        // TODO(captainurist): drop such faces instead, ids are referenced from sectors, doors, the bsp tree and saves.
        face->vertexIds.resize(2);
        face->textureUs.resize(2);
        face->textureVs.resize(2);
        return;
    }

    face->facePlane.normal = *normal;
    face->facePlane.dist = -dot(face->facePlane.normal, vertices[face->vertexIds[0]]);
    face->zCalc.init(face->facePlane);
}

void reconstruct(const IndoorLocation_MM7 &src, IndoorLocation *dst) {
    reconstruct(src.vertices, &dst->vertices);
    reconstruct(src.faces, &dst->faces);

    // reconstruct temp face data locally and insert into faces
    std::vector<int16_t> faceData;
    reconstruct(src.faceData, &faceData);

    for (size_t i = 0, j = 0; i < dst->faces.size(); ++i) {
        const int vertexCount = src.faces[i].numVertices;
        BLVFace *pFace = &dst->faces[i];

        pFace->vertexIds.assign(faceData.data() + j, faceData.data() + j + vertexCount);
        j += vertexCount + 1; // +1 to skip closing vertex in source data.

        // Skipping pXInterceptDisplacements.
        j += vertexCount + 1;

        // Skipping pYInterceptDisplacements.
        j += vertexCount + 1;

        // Skipping pZInterceptDisplacements.
        j += vertexCount + 1;

        pFace->textureUs = std::vector<int16_t>(faceData.data() + j, faceData.data() + j + vertexCount);
        j += vertexCount + 1;

        pFace->textureVs = std::vector<int16_t>(faceData.data() + j, faceData.data() + j + vertexCount);
        j += vertexCount + 1;

        if (j > faceData.size())
            throw Exception("BLV face data overflow: offset {} exceeds size {}", j, faceData.size());
    }

    for (BLVFace &face : dst->faces)
        dropDuplicateFaceVertices(&face);

    for (size_t i = 0; i < dst->faces.size(); ++i) {
        BLVFace *pFace = &dst->faces[i];

        std::string texName;
        reconstruct(src.faceTextures[i], &texName);
        pFace->SetTexture(texName);
    }

    // Reconstruct temp face extras locally and insert into faces
    std::vector<BLVFaceExtra> faceExtras;
    reconstruct(src.faceExtras, &faceExtras);

    std::string textureName;
    for (unsigned i = 0; i < faceExtras.size(); ++i) {
        reconstruct(src.faceExtraTextures[i], &textureName);

        if (textureName.empty()) {
            faceExtras[i].additionalBitmapId = -1;
        } else {
            faceExtras[i].additionalBitmapId = -1; //pBitmaps_LOD->loadTexture(textureName); // TODO(captainurist): unused for some reason.
        }
    }

    for (size_t i = 0; i < dst->faces.size(); ++i) {
        BLVFace *pFace = &dst->faces[i];
        BLVFaceExtra *pFaceExtra = &faceExtras[src.faces[i].faceExtraId];
        pFace->faceId = pFaceExtra->faceId;
        pFace->additionalBitmapId = pFaceExtra->additionalBitmapId;
        pFace->textureDeltaU = pFaceExtra->textureDeltaU;
        pFace->textureDeltaV = pFaceExtra->textureDeltaV;
        pFace->cogNumber = pFaceExtra->cogNumber;
        pFace->eventId = pFaceExtra->eventId;

        if (pFace->eventId) {
            if (pFace->hasHintOnlyEvent()) {
                pFace->attributes |= FACE_EVENT_IS_HINT;
            } else {
                pFace->attributes &= ~FACE_EVENT_IS_HINT;
            }
        }
    }

    reconstruct(src.sectors, &dst->sectors);
    reconstruct(src.sectorData, &dst->sectorData);

    for (size_t i = 0, j = 0; i < dst->sectors.size(); ++i) {
        BLVSector *dstSector = &dst->sectors[i];
        const BLVSector_MM7 &srcSector = src.sectors[i];

        dstSector->floorIds = std::span(dst->sectorData.data() + j, srcSector.numFloors);
        j += srcSector.numFloors;

        dstSector->wallIds = std::span(dst->sectorData.data() + j, srcSector.numWalls);
        j += srcSector.numWalls;

        dstSector->ceilingIds = std::span(dst->sectorData.data() + j, srcSector.numCeilings);
        j += srcSector.numCeilings;

        j += srcSector.numFluids; // Fluids not used in OE, skip.

        dstSector->portalIds = std::span(dst->sectorData.data() + j, srcSector.numPortals);
        j += srcSector.numPortals;

        dstSector->faceIds = std::span(dst->sectorData.data() + j, srcSector.numFaces);
        dstSector->nonBspFaceIds = dstSector->faceIds.subspan(0, srcSector.numNonBspFaces);
        j += srcSector.numFaces;

        j += srcSector.numCogs; // Cogs not used in OE, skip.

        dstSector->decorationIds = std::span(dst->sectorData.data() + j, srcSector.numDecorations);
        j += srcSector.numDecorations;

        j += srcSector.numMarkers; // Markers not used in OE, skip.

        if (j > dst->sectorData.size())
            throw Exception("BLV sector data overflow: offset {} exceeds size {}", j, dst->sectorData.size());
    }

    reconstruct(src.sectorLightData, &dst->sectorLightData);

    for (size_t i = 0, j = 0; i < dst->sectors.size(); ++i) {
        BLVSector *dstSector = &dst->sectors[i];
        const BLVSector_MM7 &srcSector = src.sectors[i];

        dstSector->lightIds = std::span(dst->sectorLightData.data() + j, srcSector.numLights);
        j += srcSector.numLights;

        if (j > dst->sectorLightData.size())
            throw Exception("BLV sector light data overflow: offset {} exceeds size {}", j, dst->sectorLightData.size());
    }

    reconstruct(src.decorations, &pLevelDecorations);

    std::string decorationName;
    for (size_t i = 0; i < pLevelDecorations.size(); ++i) {
        reconstruct(src.decorationNames[i], &decorationName);
        pLevelDecorations[i].uDecorationDescID = pDecorationTable->decorationId(decorationName);
    }

    reconstruct(src.lights, &dst->lights);
    reconstruct(src.bspNodes, &dst->nodes);
    reconstruct(src.spawnPoints, &dst->pSpawnPoints);
    reconstruct(src.mapOutlines, &dst->mapOutlines);
}

void deserialize(InputStream &src, IndoorLocation_MM7 *dst) {
    deserialize(src, &dst->header);
    deserialize(src, &dst->vertices);
    deserialize(src, &dst->faces);
    deserialize(src, &dst->faceData, tags::presized(dst->header.faceDataSizeBytes / sizeof(uint16_t)));
    deserialize(src, &dst->faceTextures, tags::presized(dst->faces.size()));
    deserialize(src, &dst->faceExtras);
    deserialize(src, &dst->faceExtraTextures, tags::presized(dst->faceExtras.size()));
    deserialize(src, &dst->sectors);
    deserialize(src, &dst->sectorData, tags::presized(dst->header.sectorDataSizeBytes / sizeof(uint16_t)));
    deserialize(src, &dst->sectorLightData, tags::presized(dst->header.sectorLightDataSizeBytes / sizeof(uint16_t)));
    deserialize(src, &dst->doorCount);
    deserialize(src, &dst->decorations);
    deserialize(src, &dst->decorationNames, tags::presized(dst->decorations.size()));
    deserialize(src, &dst->lights);
    deserialize(src, &dst->bspNodes);
    deserialize(src, &dst->spawnPoints);
    deserialize(src, &dst->mapOutlines);
}

void reconstruct(const IndoorLocation_MM8 &src, IndoorLocation *dst) {
    reconstruct(src.vertices, &dst->vertices);
    reconstruct(src.faces, &dst->faces);

    // reconstruct temp face data locally and insert into faces
    std::vector<int16_t> faceData;
    reconstruct(src.faceData, &faceData);

    for (size_t i = 0, j = 0; i < dst->faces.size(); ++i) {
        const int vertexCount = src.faces[i].numVertices;
        BLVFace *pFace = &dst->faces[i];

        pFace->vertexIds.assign(faceData.data() + j, faceData.data() + j + vertexCount);
        j += vertexCount + 1; // +1 to skip closing vertex in source data.

        // Skipping pXInterceptDisplacements.
        j += vertexCount + 1;

        // Skipping pYInterceptDisplacements.
        j += vertexCount + 1;

        // Skipping pZInterceptDisplacements.
        j += vertexCount + 1;

        pFace->textureUs = std::vector<int16_t>(faceData.data() + j, faceData.data() + j + vertexCount);
        j += vertexCount + 1;

        pFace->textureVs = std::vector<int16_t>(faceData.data() + j, faceData.data() + j + vertexCount);
        j += vertexCount + 1;

        if (j > faceData.size())
            throw Exception("BLV face data overflow: offset {} exceeds size {}", j, faceData.size());
    }

    for (BLVFace &face : dst->faces) {
        dropDuplicateFaceVertices(&face);
        repairFaceNormal(&face, dst->vertices, {});
    }

    for (size_t i = 0; i < dst->faces.size(); ++i) {
        BLVFace *pFace = &dst->faces[i];

        std::string texName;
        reconstruct(src.faceTextures[i], &texName);
        pFace->SetTexture(texName);
    }

    // Reconstruct temp face extras locally and insert into faces
    std::vector<BLVFaceExtra> faceExtras;
    reconstruct(src.faceExtras, &faceExtras);

    std::string textureName;
    for (size_t i = 0; i < faceExtras.size(); ++i) {
        reconstruct(src.faceExtraTextures[i], &textureName);

        if (textureName.empty())
            faceExtras[i].additionalBitmapId = -1;
        else
            faceExtras[i].additionalBitmapId = -1; //pBitmaps_LOD->loadTexture(textureName); // TODO(captainurist): unused for some reason.
    }

    for (size_t i = 0; i < dst->faces.size(); ++i) {
        BLVFace *pFace = &dst->faces[i];
        BLVFaceExtra *pFaceExtra = &faceExtras[src.faces[i].faceExtraId];
        pFace->faceId = pFaceExtra->faceId;
        pFace->additionalBitmapId = pFaceExtra->additionalBitmapId;
        pFace->textureDeltaU = pFaceExtra->textureDeltaU;
        pFace->textureDeltaV = pFaceExtra->textureDeltaV;
        pFace->cogNumber = pFaceExtra->cogNumber;
        pFace->eventId = pFaceExtra->eventId;

        if (pFace->eventId) {
            if (pFace->hasHintOnlyEvent())
                pFace->attributes |= FACE_EVENT_IS_HINT;
            else
                pFace->attributes &= ~FACE_EVENT_IS_HINT;
        }
    }

    reconstruct(src.sectors, &dst->sectors);
    reconstruct(src.sectorData, &dst->sectorData);

    for (size_t i = 0, j = 0; i < dst->sectors.size(); ++i) {
        BLVSector *dstSector = &dst->sectors[i];
        const BLVSector_MM8 &srcSector = src.sectors[i];

        dstSector->floorIds = std::span(dst->sectorData.data() + j, srcSector.numFloors);
        j += srcSector.numFloors;

        dstSector->wallIds = std::span(dst->sectorData.data() + j, srcSector.numWalls);
        j += srcSector.numWalls;

        dstSector->ceilingIds = std::span(dst->sectorData.data() + j, srcSector.numCeilings);
        j += srcSector.numCeilings;

        j += srcSector.numFluids; // Fluids not used in OE, skip.

        dstSector->portalIds = std::span(dst->sectorData.data() + j, srcSector.numPortals);
        j += srcSector.numPortals;

        dstSector->faceIds = std::span(dst->sectorData.data() + j, srcSector.numFaces);
        dstSector->nonBspFaceIds = dstSector->faceIds.subspan(0, srcSector.numNonBspFaces);
        j += srcSector.numFaces;

        j += srcSector.numCogs; // Cogs not used in OE, skip.

        dstSector->decorationIds = std::span(dst->sectorData.data() + j, srcSector.numDecorations);
        j += srcSector.numDecorations;

        j += srcSector.numMarkers; // Markers not used in OE, skip.

        if (j > dst->sectorData.size())
            throw Exception("BLV sector data overflow: offset {} exceeds size {}", j, dst->sectorData.size());
    }

    reconstruct(src.sectorLightData, &dst->sectorLightData);

    for (size_t i = 0, j = 0; i < dst->sectors.size(); ++i) {
        BLVSector *dstSector = &dst->sectors[i];
        const BLVSector_MM8 &srcSector = src.sectors[i];

        dstSector->lightIds = std::span(dst->sectorLightData.data() + j, srcSector.numLights);
        j += srcSector.numLights;

        if (j > dst->sectorLightData.size())
            throw Exception("BLV sector light data overflow: offset {} exceeds size {}", j, dst->sectorLightData.size());
    }

    reconstruct(src.decorations, &pLevelDecorations);

    std::string decorationName;
    for (size_t i = 0; i < pLevelDecorations.size(); ++i) {
        reconstruct(src.decorationNames[i], &decorationName);
        pLevelDecorations[i].uDecorationDescID = pDecorationTable->decorationId(decorationName);
    }

    reconstruct(src.lights, &dst->lights);
    reconstruct(src.bspNodes, &dst->nodes);
    reconstruct(src.spawnPoints, &dst->pSpawnPoints);
    reconstruct(src.mapOutlines, &dst->mapOutlines);
}

void deserialize(InputStream &src, IndoorLocation_MM8 *dst) {
    deserialize(src, &dst->header);
    deserialize(src, &dst->vertices);
    deserialize(src, &dst->faces);
    deserialize(src, &dst->faceData, tags::presized(dst->header.faceDataSizeBytes / sizeof(uint16_t)));
    deserialize(src, &dst->faceTextures, tags::presized(dst->faces.size()));
    deserialize(src, &dst->faceExtras);
    deserialize(src, &dst->faceExtraTextures, tags::presized(dst->faceExtras.size()));
    deserialize(src, &dst->sectors);
    deserialize(src, &dst->sectorData, tags::presized(dst->header.sectorDataSizeBytes / sizeof(uint16_t)));
    deserialize(src, &dst->sectorLightData, tags::presized(dst->header.sectorLightDataSizeBytes / sizeof(uint16_t)));
    deserialize(src, &dst->doorCount);
    deserialize(src, &dst->decorations);
    deserialize(src, &dst->decorationNames, tags::presized(dst->decorations.size()));
    deserialize(src, &dst->lights);
    deserialize(src, &dst->bspNodes);
    deserialize(src, &dst->spawnPoints);
    deserialize(src, &dst->mapOutlines);
}

void snapshot(const IndoorLocation &src, IndoorDelta_MM7 *dst) {
    snapshot(src.dlv, &dst->header.info);
    dst->header.totalFacesCount = src.faces.size();
    dst->header.bmodelCount = 0;
    dst->header.decorationCount = pLevelDecorations.size();

    snapshot(src._visible_outlines, &dst->visibleOutlines);

    // Symmetric to what's happening in reconstruct - not all of the attributes need to be saved in a delta.
    dst->faceAttributes.clear();
    for (const BLVFace &pFace : pIndoor->faces)
        dst->faceAttributes.push_back(std::to_underlying(pFace.attributes & ~(FACE_EVENT_IS_HINT | FACE_ANIMATED)));

    dst->decorationFlags.clear();
    for (const LevelDecoration &decoration : pLevelDecorations)
        dst->decorationFlags.push_back(std::to_underlying(decoration.uFlags));

    // TODO(captainurist): vanilla MM7 only allocated memory for 500 actors, 1000 sprite objects, and 20 chests at
    //                     runtime. We should either cap these or fail gracefully on save to maintain compatibility.
    snapshot(pActors, &dst->actors);
    snapshot(pSpriteObjects, &dst->spriteObjects);
    snapshot(vChests, &dst->chests);
    snapshot(src.doors, &dst->doors);
    snapshot(src.doorsData, &dst->doorsData);
    snapshot(engine->_persistentVariables, &dst->eventVariables);
    memzero(&dst->weather); // Indoor maps have no weather.
    dst->lastVisitTime = src.lastVisitTime.ticks();
}

void reconstruct(const IndoorDelta_MM7 &src, IndoorLocation *dst) {
    reconstruct(src.header.info, &dst->dlv); // XXX
    reconstruct(src.visibleOutlines, &dst->_visible_outlines);

    for (size_t i = 0; i < dst->mapOutlines.size(); ++i) {
        BLVMapOutline *pVertex = &dst->mapOutlines[i];
        if ((uint8_t)(1 << (7 - i % 8)) & dst->_visible_outlines[i / 8])
            pVertex->uFlags |= 1;
    }

    // Not all of the attributes need to be restored.
    size_t attributeIndex = 0;
    for (BLVFace &face : dst->faces) {
        face.attributes &= FACE_ANIMATED | FACE_EVENT_IS_HINT;
        face.attributes |= FaceAttributes(src.faceAttributes[attributeIndex++]) & ~(FACE_EVENT_IS_HINT | FACE_ANIMATED);
    }

    for (size_t i = 0; i < pLevelDecorations.size(); ++i)
        pLevelDecorations[i].uFlags = LevelDecorationFlags(src.decorationFlags[i]);

    reconstruct(src.actors, &pActors);
    nextActorReuseScanStart = 0;
    for (size_t i = 0; i < pActors.size(); i++)
        pActors[i].id = i;

    reconstruct(src.spriteObjects, &pSpriteObjects);

    for (size_t i = 0; i < pSpriteObjects.size(); ++i) {
        if (pSpriteObjects[i].containing_item.itemId != ITEM_NULL && !(pSpriteObjects[i].uAttributes & SPRITE_MISSILE)) {
            pSpriteObjects[i].spriteId = static_cast<SpriteId>(pItemTable->items[pSpriteObjects[i].containing_item.itemId].spriteId);
            pSpriteObjects[i].uObjectDescID = pObjectTable->ObjectIDByItemID(pSpriteObjects[i].spriteId);
        }
    }

    vChests.resize(src.chests.size());
    for (size_t i = 0; i < src.chests.size(); ++i)
        reconstruct(src.chests[i], &vChests[i], tags::context<int>(i));

    reconstruct(src.doors, &dst->doors);
    reconstruct(src.doorsData, &dst->doorsData);

    for (size_t i = 0, j = 0; i < dst->doors.size(); ++i) {
        BLVDoor *pDoor = &dst->doors[i];

        pDoor->pVertexIDs = dst->doorsData.data() + j;
        j += pDoor->numVertices;

        pDoor->pFaceIDs = dst->doorsData.data() + j;
        j += pDoor->numFaces;

        pDoor->pSectorIDs = dst->doorsData.data() + j;
        j += pDoor->numSectors;

        pDoor->pDeltaUs = dst->doorsData.data() + j;
        j += pDoor->numFaces;

        pDoor->pDeltaVs = dst->doorsData.data() + j;
        j += pDoor->numFaces;

        size_t xOffsetsStart = j;
        j += pDoor->numOffsets;

        size_t yOffsetsStart = j;
        j += pDoor->numOffsets;

        size_t zOffsetsStart = j;
        j += pDoor->numOffsets;

        if (j > dst->doorsData.size())
            throw Exception("BLV door data overflow: offset {} exceeds size {}", j, dst->doorsData.size());

        pDoor->offsets.resize(pDoor->numOffsets);
        for (size_t k = 0; k < pDoor->numOffsets; ++k)
            pDoor->offsets[k] = Vec3f(dst->doorsData[xOffsetsStart + k], dst->doorsData[yOffsetsStart + k], dst->doorsData[zOffsetsStart + k]);
    }

    for (size_t i = 0; i < dst->doors.size(); ++i) {
        BLVDoor *pDoor = &dst->doors[i];

        for (int j = 0; j < pDoor->numFaces; ++j) {
            BLVFace *pFace = &dst->faces[pDoor->pFaceIDs[j]];
            pDoor->pDeltaUs[j] = pFace->textureDeltaU;
            pDoor->pDeltaVs[j] = pFace->textureDeltaV;
        }
    }

    std::vector<Vec3f> closedVertices;
    if (!dst->doors.empty()) {
        closedVertices = dst->vertices;
        for (const BLVDoor &door : dst->doors)
            for (int i = 0; i < door.numVertices; ++i)
                closedVertices[door.pVertexIDs[i]] = door.direction * door.moveLength + door.offsets[i];
    }

    for (BLVFace &face : dst->faces)
        repairFaceNormal(&face, dst->vertices, closedVertices);

    reconstruct(src.eventVariables, &engine->_persistentVariables);
    dst->lastVisitTime = Time::fromTicks(src.lastVisitTime);
}

void serialize(const IndoorDelta_MM7 &src, OutputStream *dst) {
    serialize(src.header, dst);
    serialize(src.visibleOutlines, dst);
    serialize(src.faceAttributes, dst, tags::unsized);
    serialize(src.decorationFlags, dst, tags::unsized);
    serialize(src.actors, dst);
    serialize(src.spriteObjects, dst);
    serialize(src.chests, dst);
    serialize(src.doors, dst, tags::unsized);
    serialize(src.doorsData, dst, tags::unsized);
    serialize(src.eventVariables, dst);
    serialize(src.lastVisitTime, dst);
    serialize(src.weather, dst);
}

void deserialize(InputStream &src, IndoorDelta_MM7 *dst, ContextTag<IndoorLocation_MM7> ctx) {
    deserialize(src, &dst->header);
    deserialize(src, &dst->visibleOutlines);
    deserialize(src, &dst->faceAttributes, tags::presized(ctx->faces.size()));
    deserialize(src, &dst->decorationFlags, tags::presized(ctx->decorations.size()));
    deserialize(src, &dst->actors);
    deserialize(src, &dst->spriteObjects);
    deserialize(src, &dst->chests);
    deserialize(src, &dst->doors, tags::presized(ctx->doorCount));
    deserialize(src, &dst->doorsData, tags::presized(ctx->header.doorsDataSizeBytes / sizeof(int16_t)));
    deserialize(src, &dst->eventVariables);
    deserialize(src, &dst->lastVisitTime);
    deserialize(src, &dst->weather);
}

// Mirrors `snapshot(const IndoorLocation &, IndoorDelta_MM7 *)` field-for-field - the only
// differences are the wider `Actor_MM8` (see `IndoorDelta_MM8`'s struct comment) and the trailing
// `mapNotes` block, which is zero-filled since OpenEnroth has no runtime automap-note state to
// snapshot from yet (see `MapNote_MM8`).
void snapshot(const IndoorLocation &src, IndoorDelta_MM8 *dst) {
    dst->header = {}; // The unmodelled dwords go out as zero, the original crashes on garbage there.
    snapshot(src.dlv, &dst->header.info);
    dst->header.totalFacesCount = src.faces.size();
    dst->header.bmodelCount = 0;
    dst->header.decorationCount = pLevelDecorations.size();

    snapshot(src._visible_outlines, &dst->visibleOutlines);

    // Symmetric to what's happening in reconstruct - not all of the attributes need to be saved in a delta.
    dst->faceAttributes.clear();
    for (const BLVFace &pFace : pIndoor->faces)
        dst->faceAttributes.push_back(std::to_underlying(pFace.attributes & ~(FACE_EVENT_IS_HINT | FACE_ANIMATED)));

    dst->decorationFlags.clear();
    for (const LevelDecoration &decoration : pLevelDecorations)
        dst->decorationFlags.push_back(std::to_underlying(decoration.uFlags));

    snapshot(pActors, &dst->actors);
    snapshot(pSpriteObjects, &dst->spriteObjects);
    snapshot(vChests, &dst->chests);
    snapshot(src.doors, &dst->doors);
    snapshot(src.doorsData, &dst->doorsData);
    snapshot(engine->_persistentVariables, &dst->eventVariables);
    memzero(&dst->weather); // Indoor maps have no weather.
    dst->lastVisitTime = src.lastVisitTime.ticks();
    dst->mapNotes = {};
}

void reconstruct(const IndoorDelta_MM8 &src, IndoorLocation *dst) {
    reconstruct(src.header.info, &dst->dlv); // XXX
    reconstruct(src.visibleOutlines, &dst->_visible_outlines);

    for (size_t i = 0; i < dst->mapOutlines.size(); ++i) {
        BLVMapOutline *pVertex = &dst->mapOutlines[i];
        if ((uint8_t)(1 << (7 - i % 8)) & dst->_visible_outlines[i / 8])
            pVertex->uFlags |= 1;
    }

    // Not all of the attributes need to be restored.
    size_t attributeIndex = 0;
    for (BLVFace &face : dst->faces) {
        face.attributes &= FACE_ANIMATED | FACE_EVENT_IS_HINT;
        face.attributes |= FaceAttributes(src.faceAttributes[attributeIndex++]) & ~(FACE_EVENT_IS_HINT | FACE_ANIMATED);
    }

    for (size_t i = 0; i < pLevelDecorations.size(); ++i)
        pLevelDecorations[i].uFlags = LevelDecorationFlags(src.decorationFlags[i]);

    reconstruct(src.actors, &pActors);
    nextActorReuseScanStart = 0;
    for (size_t i = 0; i < pActors.size(); i++)
        pActors[i].id = i;

    reconstruct(src.spriteObjects, &pSpriteObjects);

    for (size_t i = 0; i < pSpriteObjects.size(); ++i) {
        if (pSpriteObjects[i].containing_item.itemId != ITEM_NULL && !(pSpriteObjects[i].uAttributes & SPRITE_MISSILE)) {
            pSpriteObjects[i].spriteId = static_cast<SpriteId>(pItemTable->items[pSpriteObjects[i].containing_item.itemId].spriteId);
            pSpriteObjects[i].uObjectDescID = pObjectTable->ObjectIDByItemID(pSpriteObjects[i].spriteId);
        }
    }

    vChests.resize(src.chests.size());
    for (size_t i = 0; i < src.chests.size(); ++i)
        reconstruct(src.chests[i], &vChests[i], tags::context<int>(i));

    reconstruct(src.doors, &dst->doors);
    reconstruct(src.doorsData, &dst->doorsData);

    for (unsigned i = 0, j = 0; i < dst->doors.size(); ++i) {
        BLVDoor *pDoor = &dst->doors[i];

        pDoor->pVertexIDs = dst->doorsData.data() + j;
        j += pDoor->numVertices;

        pDoor->pFaceIDs = dst->doorsData.data() + j;
        j += pDoor->numFaces;

        pDoor->pSectorIDs = dst->doorsData.data() + j;
        j += pDoor->numSectors;

        pDoor->pDeltaUs = dst->doorsData.data() + j;
        j += pDoor->numFaces;

        pDoor->pDeltaVs = dst->doorsData.data() + j;
        j += pDoor->numFaces;

        size_t xOffsetsStart = j;
        j += pDoor->numOffsets;

        size_t yOffsetsStart = j;
        j += pDoor->numOffsets;

        size_t zOffsetsStart = j;
        j += pDoor->numOffsets;

        if (j > dst->doorsData.size())
            throw Exception("BLV door data overflow: offset {} exceeds size {}", j, dst->doorsData.size());

        pDoor->offsets.resize(pDoor->numOffsets);
        for (size_t k = 0; k < pDoor->numOffsets; ++k)
            pDoor->offsets[k] = Vec3f(dst->doorsData[xOffsetsStart + k], dst->doorsData[yOffsetsStart + k], dst->doorsData[zOffsetsStart + k]);
    }

    for (size_t i = 0; i < dst->doors.size(); ++i) {
        BLVDoor *pDoor = &dst->doors[i];

        for (unsigned j = 0; j < pDoor->numFaces; ++j) {
            BLVFace *pFace = &dst->faces[pDoor->pFaceIDs[j]];
            pDoor->pDeltaUs[j] = pFace->textureDeltaU;
            pDoor->pDeltaVs[j] = pFace->textureDeltaV;
        }
    }

    reconstruct(src.eventVariables, &engine->_persistentVariables);
    dst->lastVisitTime = Time::fromTicks(src.lastVisitTime);

    // `src.mapNotes` is intentionally not reconstructed - MM8's automap notes have no runtime equivalent in
    // OpenEnroth yet, see `MapNote_MM8`.
}

void serialize(const IndoorDelta_MM8 &src, OutputStream *dst) {
    serialize(src.header, dst);
    serialize(src.visibleOutlines, dst);
    serialize(src.faceAttributes, dst, tags::unsized);
    serialize(src.decorationFlags, dst, tags::unsized);
    serialize(src.actors, dst);
    serialize(src.spriteObjects, dst);
    serialize(src.chests, dst);
    serialize(src.doors, dst, tags::unsized);
    serialize(src.doorsData, dst, tags::unsized);
    serialize(src.eventVariables, dst);
    serialize(src.lastVisitTime, dst);
    serialize(src.weather, dst);
    serialize(src.mapNotes, dst);
}

void deserialize(InputStream &src, IndoorDelta_MM8 *dst, ContextTag<IndoorLocation_MM8> ctx) {
    deserialize(src, &dst->header);
    deserialize(src, &dst->visibleOutlines);
    deserialize(src, &dst->faceAttributes, tags::presized(ctx->faces.size()));
    deserialize(src, &dst->decorationFlags, tags::presized(ctx->decorations.size()));
    deserialize(src, &dst->actors);
    deserialize(src, &dst->spriteObjects);
    deserialize(src, &dst->chests);
    deserialize(src, &dst->doors, tags::presized(ctx->doorCount));
    deserialize(src, &dst->doorsData, tags::presized(ctx->header.doorsDataSizeBytes / sizeof(int16_t)));
    deserialize(src, &dst->eventVariables);
    deserialize(src, &dst->lastVisitTime);
    deserialize(src, &dst->weather);
    deserialize(src, &dst->mapNotes);
}

void reconstruct(std::tuple<const BSPModelData_MM7 &, const BSPModelExtras_MM7 &> src, BSPModel *dst,
                 std::vector<Vec3f> *locationVertices, std::vector<BLVFace> *locationFaces) {
    const auto &[srcData, srcExtras] = src;

    // dst->index is set externally.
    dst->position = srcData.position.toFloat();
    dst->boundingBox.x1 = srcData.minX;
    dst->boundingBox.y1 = srcData.minY;
    dst->boundingBox.z1 = srcData.minZ;
    dst->boundingBox.x2 = srcData.maxX;
    dst->boundingBox.y2 = srcData.maxY;
    dst->boundingBox.z2 = srcData.maxZ;
    dst->boundingCenter = srcData.boundingCenter.toFloat();
    dst->boundingRadius = srcData.boundingRadius;

    const int vertexOffset = locationVertices->size();
    std::vector<Vec3f> vertices;
    reconstruct(srcExtras.vertices, &vertices);
    locationVertices->insert(locationVertices->end(), vertices.begin(), vertices.end());

    const int faceOffset = locationFaces->size();
    locationFaces->resize(faceOffset + srcExtras.faces.size());
    std::span<BLVFace> faces = std::span(*locationFaces).subspan(faceOffset);
    for (int i = 0; i < faces.size(); i++) {
        reconstruct(srcExtras.faces[i], &faces[i], tags::context(faceOffset + i)); // tag to set faceId
        for (int &vertexId : faces[i].vertexIds)
            vertexId += vertexOffset;
    }

    for (BLVFace &face : faces) {
        dropDuplicateFaceVertices(&face);
        repairFaceNormal(&face, *locationVertices, {});
    }

    reconstruct(srcExtras.bspNodes, &dst->nodes);

    std::string textureName;
    for (size_t i = 0; i < faces.size(); ++i) {
        reconstruct(srcExtras.faceTextures[i], &textureName);
        faces[i].SetTexture(textureName);

        if (faces[i].eventId) {
            if (faces[i].hasHintOnlyEvent()) {
                faces[i].attributes |= FACE_EVENT_IS_HINT;
            } else {
                faces[i].attributes &= ~FACE_EVENT_IS_HINT;
            }
        }
    }

    dst->faces.resize(faces.size());
    std::iota(dst->faces.begin(), dst->faces.end(), faceOffset);
}

static int mapToGlobalTileId(const std::array<int, 4> &baseIds, int localTileId) {
    // Tiles in tilemap:
    // [0..90) are mapped as-is, but seem to be mostly invalid. Only global tile ids [1..12] are valid (all are dirt),
    //         the rest are "pending", effectively invalid.
    // [90..126) map to tileset #1.
    // [126..162) map to tileset #2.
    // [162..198) map to tileset #3.
    // [198..234) map to tileset #4 (road).
    // [234..255) are invalid.
    if (localTileId < 90)
        return localTileId;

    if (localTileId >= 234)
        return 0;

    int tilesetIndex = (localTileId - 90) / 36;
    int tilesetOffset = (localTileId - 90) % 36;
    return baseIds[tilesetIndex] + tilesetOffset;
}

void reconstruct(const OutdoorLocation_MM7 &src, OutdoorTerrain *dst) {
    std::array<int, 4> baseTileIds;
    for (int i = 0; i < 4; i++) {
        reconstruct(src.tileTypes[i].tileset, &dst->_tilesets[i]);
        baseTileIds[i] = pTileTable->tileId(dst->_tilesets[i], isRoad(dst->_tilesets[i]) ? TILE_VARIANT_ROAD_N_S_E_W : TILE_VARIANT_BASE1);
    }

    for (int y = 0; y < 128; y++)
        for (int x = 0; x < 128; x++)
            dst->_heightMap[y][x] = src.heightMap[y * 128 + x];

    for (int y = 0; y < 127; y++)
        for (int x = 0; x < 127; x++)
            dst->_originalTileMap[y][x] = mapToGlobalTileId(baseTileIds, src.tileMap[y * 128 + x]);

    dst->recalculateNormals();
    dst->recalculateTransitions(&dst->_tileMap);

    dst->_tileMap = Image<int16_t>::copy(dst->_originalTileMap);
}

void reconstruct(const OutdoorLocation_MM7 &src, OutdoorLocation *dst) {
    reconstruct(src.skyTexture, &dst->sky_texture_filename);
    reconstruct(src, &dst->pTerrain);

    dst->pBModels.clear();
    dst->vertices.clear();
    dst->faces.clear();
    size_t totalVertices = 0;
    size_t totalFaces = 0;
    for (const BSPModelExtras_MM7 &extras : src.modelExtras) {
        totalVertices += extras.vertices.size();
        totalFaces += extras.faces.size();
    }
    dst->vertices.reserve(totalVertices);
    dst->faces.reserve(totalFaces);
    for (size_t i = 0; i < src.models.size(); i++) {
        BSPModel &model = dst->pBModels.emplace_back();
        model.index = i;
        reconstruct(std::forward_as_tuple(src.models[i], src.modelExtras[i]), &model, &dst->vertices, &dst->faces);

        // Recalculate bounding spheres, the ones stored in data files are borked.
        model.boundingCenter = model.boundingBox.center().toFloat();
        model.boundingRadius = model.boundingBox.size().toFloat().length() / 2.0f;
    }

    reconstruct(src.decorations, &pLevelDecorations);

    std::string decorationName;
    for (size_t i = 0; i < pLevelDecorations.size(); ++i) {
        reconstruct(src.decorationNames[i], &decorationName);
        pLevelDecorations[i].uDecorationDescID = pDecorationTable->decorationId(decorationName);
    }

    reconstruct(src.decorationPidList, &dst->pFaceIDLIST);
    reconstruct(src.decorationMap, &dst->pOMAP);
    reconstruct(src.spawnPoints, &dst->pSpawnPoints);
}

void deserialize(InputStream &src, OutdoorLocation_MM7 *dst) {
    deserialize(src, &dst->name);
    deserialize(src, &dst->fileName);
    deserialize(src, &dst->description);
    deserialize(src, &dst->skyTexture);
    deserialize(src, &dst->groundTilesetUnused);
    deserialize(src, &dst->tileTypes);
    deserialize(src, &dst->heightMap);
    deserialize(src, &dst->tileMap);
    deserialize(src, &dst->attributeMap);
    deserialize(src, &dst->normalCount);
    deserialize(src, &dst->someOtherMap);
    deserialize(src, &dst->normalMap);
    deserialize(src, &dst->normals, tags::presized(dst->normalCount));
    deserialize(src, &dst->models);

    dst->modelExtras.clear();
    for (const BSPModelData_MM7 &model : dst->models) {
        BSPModelExtras_MM7 &extra = dst->modelExtras.emplace_back();
        deserialize(src, &extra.vertices, tags::presized(model.numVertices));
        deserialize(src, &extra.faces, tags::presized(model.numFaces));
        deserialize(src, &extra.facesOrdering, tags::presized(model.numFaces));
        deserialize(src, &extra.bspNodes, tags::presized(model.numNodes));
        deserialize(src, &extra.faceTextures, tags::presized(model.numFaces));
    }

    deserialize(src, &dst->decorations);
    deserialize(src, &dst->decorationNames, tags::presized(dst->decorations.size()));
    deserialize(src, &dst->decorationPidList);
    deserialize(src, &dst->decorationMap);
    deserialize(src, &dst->spawnPoints);
}

void reconstruct(const OutdoorLocation_MM8 &src, OutdoorTerrain *dst) {
    std::array<int, 4> baseTileIds;
    for (int i = 0; i < 4; i++) {
        reconstruct(src.tileTypes[i].tileset, &dst->_tilesets[i]);
        baseTileIds[i] = pTileTable->tileId(dst->_tilesets[i], isRoad(dst->_tilesets[i]) ? TILE_VARIANT_ROAD_N_S_E_W : TILE_VARIANT_BASE1);
    }

    for (int y = 0; y < 128; y++)
        for (int x = 0; x < 128; x++)
            dst->_heightMap[y][x] = src.heightMap[y * 128 + x];

    for (int y = 0; y < 127; y++)
        for (int x = 0; x < 127; x++)
            dst->_originalTileMap[y][x] = mapToGlobalTileId(baseTileIds, src.tileMap[y * 128 + x]);

    dst->recalculateNormals();
    dst->recalculateTransitions(&dst->_tileMap);

    dst->_tileMap = Image<int16_t>::copy(dst->_originalTileMap);
}

void reconstruct(const OutdoorLocation_MM8 &src, OutdoorLocation *dst) {
    reconstruct(src.skyTexture, &dst->sky_texture_filename);
    reconstruct(src, &dst->pTerrain);

    dst->pBModels.clear();
    dst->vertices.clear();
    dst->faces.clear();
    size_t totalVertices = 0;
    size_t totalFaces = 0;
    for (const BSPModelExtras_MM7 &extras : src.modelExtras) {
        totalVertices += extras.vertices.size();
        totalFaces += extras.faces.size();
    }
    dst->vertices.reserve(totalVertices);
    dst->faces.reserve(totalFaces);
    for (size_t i = 0; i < src.models.size(); i++) {
        BSPModel &model = dst->pBModels.emplace_back();
        model.index = i;
        reconstruct(std::forward_as_tuple(src.models[i], src.modelExtras[i]), &model, &dst->vertices, &dst->faces);

        // Recalculate bounding spheres, the ones stored in data files are borked.
        model.boundingCenter = model.boundingBox.center().toFloat();
        model.boundingRadius = model.boundingBox.size().toFloat().length() / 2.0f;
    }

    reconstruct(src.decorations, &pLevelDecorations);

    std::string decorationName;
    for (size_t i = 0; i < pLevelDecorations.size(); ++i) {
        reconstruct(src.decorationNames[i], &decorationName);
        pLevelDecorations[i].uDecorationDescID = pDecorationTable->decorationId(decorationName);
    }

    reconstruct(src.decorationPidList, &dst->pFaceIDLIST);
    reconstruct(src.decorationMap, &dst->pOMAP);
    reconstruct(src.spawnPoints, &dst->pSpawnPoints);
}

void deserialize(InputStream &src, OutdoorLocation_MM8 *dst) {
    deserialize(src, &dst->name);
    deserialize(src, &dst->fileName);
    deserialize(src, &dst->description);
    deserialize(src, &dst->skyTexture);
    deserialize(src, &dst->groundTilesetUnused);
    deserialize(src, &dst->tileTypes);
    deserialize(src, &dst->attributes);
    deserialize(src, &dst->heightMap);
    deserialize(src, &dst->tileMap);
    deserialize(src, &dst->attributeMap);
    deserialize(src, &dst->normalCount);
    deserialize(src, &dst->someOtherMap);
    deserialize(src, &dst->normalMap);
    deserialize(src, &dst->normals, tags::presized(dst->normalCount));
    deserialize(src, &dst->models);

    dst->modelExtras.clear();
    for (const BSPModelData_MM7 &model : dst->models) {
        BSPModelExtras_MM7 &extra = dst->modelExtras.emplace_back();
        deserialize(src, &extra.vertices, tags::presized(model.numVertices));
        deserialize(src, &extra.faces, tags::presized(model.numFaces));
        deserialize(src, &extra.facesOrdering, tags::presized(model.numFaces));
        deserialize(src, &extra.bspNodes, tags::presized(model.numNodes));
        deserialize(src, &extra.faceTextures, tags::presized(model.numFaces));
    }

    deserialize(src, &dst->decorations);
    deserialize(src, &dst->decorationNames, tags::presized(dst->decorations.size()));
    deserialize(src, &dst->decorationPidList);
    deserialize(src, &dst->decorationMap);
    deserialize(src, &dst->spawnPoints);
}

void snapshot(const OutdoorLocation &src, OutdoorDelta_MM7 *dst) {
    snapshot(src.ddm, &dst->header.info);
    dst->header.totalFacesCount = src.faces.size();
    dst->header.bmodelCount = src.pBModels.size();
    dst->header.decorationCount = pLevelDecorations.size();

    snapshot(src.uFullyRevealedCellOnMap, &dst->fullyRevealedCells);
    snapshot(src.uPartiallyRevealedCellOnMap, &dst->partiallyRevealedCells);

    // Symmetric to what's happening in reconstruct - no all attributes need to be saved in a delta.
    dst->faceAttributes.clear();
    for (const BLVFace &face : src.faces)
        dst->faceAttributes.push_back(std::to_underlying(face.attributes & ~(FACE_EVENT_IS_HINT | FACE_ANIMATED)));

    dst->decorationFlags.clear();
    for (const LevelDecoration &decoration : pLevelDecorations)
        dst->decorationFlags.push_back(std::to_underlying(decoration.uFlags));

    // TODO(captainurist): vanilla MM7 only allocated memory for 500 actors, 1000 sprite objects, and 20 chests at
    //                     runtime. We should either cap these or fail gracefully on save to maintain compatibility.
    snapshot(pActors, &dst->actors);
    snapshot(pSpriteObjects, &dst->spriteObjects);
    snapshot(vChests, &dst->chests);
    snapshot(engine->_persistentVariables, &dst->eventVariables);
    snapshot(src.weather, &dst->weather);
    dst->lastVisitTime = src.lastVisitTime.ticks();
}

void reconstruct(const OutdoorDelta_MM7 &src, OutdoorLocation *dst) {
    reconstruct(src.header.info, &dst->ddm);
    reconstruct(src.fullyRevealedCells, &dst->uFullyRevealedCellOnMap);
    reconstruct(src.partiallyRevealedCells, &dst->uPartiallyRevealedCellOnMap);

    // Not all of the attributes need to be restored.
    for (size_t i = 0; i < dst->faces.size(); ++i) {
        BLVFace &face = dst->faces[i];
        face.attributes &= FACE_ANIMATED | FACE_EVENT_IS_HINT;
        face.attributes |= FaceAttributes(src.faceAttributes[i]) & ~(FACE_EVENT_IS_HINT | FACE_ANIMATED);
    }

    for (size_t i = 0; i < pLevelDecorations.size(); ++i)
        pLevelDecorations[i].uFlags = LevelDecorationFlags(src.decorationFlags[i]);

    reconstruct(src.actors, &pActors);
    nextActorReuseScanStart = 0;
    for (size_t i = 0; i < pActors.size(); i++)
        pActors[i].id = i;

    reconstruct(src.spriteObjects, &pSpriteObjects);

    vChests.resize(src.chests.size());
    for (size_t i = 0; i < src.chests.size(); ++i)
        reconstruct(src.chests[i], &vChests[i], tags::context<int>(i));

    reconstruct(src.eventVariables, &engine->_persistentVariables);
    reconstruct(src.weather, &dst->weather);
    dst->lastVisitTime = Time::fromTicks(src.lastVisitTime);
}

void serialize(const OutdoorDelta_MM7 &src, OutputStream *dst) {
    serialize(src.header, dst);
    serialize(src.fullyRevealedCells, dst);
    serialize(src.partiallyRevealedCells, dst);
    serialize(src.faceAttributes, dst, tags::unsized);
    serialize(src.decorationFlags, dst, tags::unsized);
    serialize(src.actors, dst);
    serialize(src.spriteObjects, dst);
    serialize(src.chests, dst);
    serialize(src.eventVariables, dst);
    serialize(src.lastVisitTime, dst);
    serialize(src.weather, dst);
}

void deserialize(InputStream &src, OutdoorDelta_MM7 *dst, ContextTag<OutdoorLocation_MM7> ctx) {
    size_t totalFaces = 0;
    for (const BSPModelData_MM7 &model : ctx->models)
        totalFaces += model.numFaces;

    deserialize(src, &dst->header);
    deserialize(src, &dst->fullyRevealedCells);
    deserialize(src, &dst->partiallyRevealedCells);
    deserialize(src, &dst->faceAttributes, tags::presized(totalFaces));
    deserialize(src, &dst->decorationFlags, tags::presized(ctx->decorations.size()));
    deserialize(src, &dst->actors);
    deserialize(src, &dst->spriteObjects);
    deserialize(src, &dst->chests);
    deserialize(src, &dst->eventVariables);
    deserialize(src, &dst->lastVisitTime);
    deserialize(src, &dst->weather);
}

// Mirrors `snapshot(const OutdoorLocation &, OutdoorDelta_MM7 *)` field-for-field - the only
// differences are the wider `Actor_MM8` (see `OutdoorDelta_MM8`'s struct comment) and the trailing
// `mapNotes`/`mapNotesTrailer` tail. `mapNotes` is zero-filled since OpenEnroth has no runtime
// automap-note state to snapshot from yet (see `MapNote_MM8`). `mapNotesTrailer` is always written as
// 0, as in every `.ddm` saved by the original game that was examined (see the struct comment).
void snapshot(const OutdoorLocation &src, OutdoorDelta_MM8 *dst) {
    dst->header = {}; // The unmodelled dwords go out as zero, the original crashes on garbage there.
    snapshot(src.ddm, &dst->header.info);
    dst->header.totalFacesCount = src.faces.size();
    dst->header.bmodelCount = src.pBModels.size();
    dst->header.decorationCount = pLevelDecorations.size();

    snapshot(src.uFullyRevealedCellOnMap, &dst->fullyRevealedCells);
    snapshot(src.uPartiallyRevealedCellOnMap, &dst->partiallyRevealedCells);

    // Symmetric to what's happening in reconstruct - no all attributes need to be saved in a delta.
    dst->faceAttributes.clear();
    for (const BLVFace &face : src.faces)
        dst->faceAttributes.push_back(std::to_underlying(face.attributes & ~(FACE_EVENT_IS_HINT | FACE_ANIMATED)));

    dst->decorationFlags.clear();
    for (const LevelDecoration &decoration : pLevelDecorations)
        dst->decorationFlags.push_back(std::to_underlying(decoration.uFlags));

    snapshot(pActors, &dst->actors);
    snapshot(pSpriteObjects, &dst->spriteObjects);
    snapshot(vChests, &dst->chests);
    snapshot(engine->_persistentVariables, &dst->eventVariables);
    snapshot(src.weather, &dst->weather);
    dst->lastVisitTime = src.lastVisitTime.ticks();
    dst->mapNotes = {};
    dst->mapNotesTrailer = 0;
}

void reconstruct(const OutdoorDelta_MM8 &src, OutdoorLocation *dst) {
    reconstruct(src.header.info, &dst->ddm);
    reconstruct(src.fullyRevealedCells, &dst->uFullyRevealedCellOnMap);
    reconstruct(src.partiallyRevealedCells, &dst->uPartiallyRevealedCellOnMap);

    // Not all of the attributes need to be restored.
    for (size_t i = 0; i < dst->faces.size(); ++i) {
        BLVFace &face = dst->faces[i];
        face.attributes &= FACE_ANIMATED | FACE_EVENT_IS_HINT;
        face.attributes |= FaceAttributes(src.faceAttributes[i]) & ~(FACE_EVENT_IS_HINT | FACE_ANIMATED);
    }

    for (size_t i = 0; i < pLevelDecorations.size(); ++i)
        pLevelDecorations[i].uFlags = LevelDecorationFlags(src.decorationFlags[i]);

    reconstruct(src.actors, &pActors);
    nextActorReuseScanStart = 0;
    for (size_t i = 0; i < pActors.size(); i++)
        pActors[i].id = i;

    reconstruct(src.spriteObjects, &pSpriteObjects);

    vChests.resize(src.chests.size());
    for (size_t i = 0; i < src.chests.size(); ++i)
        reconstruct(src.chests[i], &vChests[i], tags::context<int>(i));

    reconstruct(src.eventVariables, &engine->_persistentVariables);
    reconstruct(src.weather, &dst->weather);
    dst->lastVisitTime = Time::fromTicks(src.lastVisitTime);

    // `src.mapNotes`/`src.mapNotesTrailer` are intentionally not reconstructed - MM8's automap notes have no
    // runtime equivalent in OpenEnroth yet, see `MapNote_MM8`.
}

void serialize(const OutdoorDelta_MM8 &src, OutputStream *dst) {
    serialize(src.header, dst);
    serialize(src.fullyRevealedCells, dst);
    serialize(src.partiallyRevealedCells, dst);
    serialize(src.faceAttributes, dst, tags::unsized);
    serialize(src.decorationFlags, dst, tags::unsized);
    serialize(src.actors, dst);
    serialize(src.spriteObjects, dst);
    serialize(src.chests, dst);
    serialize(src.eventVariables, dst);
    serialize(src.lastVisitTime, dst);
    serialize(src.weather, dst);
    serialize(src.mapNotes, dst);
    serialize(src.mapNotesTrailer, dst);
}

void deserialize(InputStream &src, OutdoorDelta_MM8 *dst, ContextTag<OutdoorLocation_MM8> ctx) {
    size_t totalFaces = 0;
    for (const BSPModelData_MM7 &model : ctx->models)
        totalFaces += model.numFaces;

    deserialize(src, &dst->header);
    deserialize(src, &dst->fullyRevealedCells);
    deserialize(src, &dst->partiallyRevealedCells);
    deserialize(src, &dst->faceAttributes, tags::presized(totalFaces));
    deserialize(src, &dst->decorationFlags, tags::presized(ctx->decorations.size()));
    deserialize(src, &dst->actors);
    deserialize(src, &dst->spriteObjects);
    deserialize(src, &dst->chests);
    deserialize(src, &dst->eventVariables);
    deserialize(src, &dst->lastVisitTime);
    deserialize(src, &dst->weather);
    deserialize(src, &dst->mapNotes);

    // Only a `.ddm` saved by the original game carries this trailing dword, the `games.lod` template doesn't.
    if (src.position() < src.size())
        deserialize(src, &dst->mapNotesTrailer);
}

void snapshot(const Party &src, MM8PartyExtra_MM7 *dst) {
    for (size_t i = 0; i < dst->rosterIds.size(); i++)
        dst->rosterIds[i] = src.pCharacters[i].rosterId;

    snapshot(src.pCharacters[4], &dst->fifthCharacter);

    dst->innMembers.clear();
    for (const Character &character : src.mm8Roster.members()) {
        MM8PartyExtraMember_MM7 member = {};
        member.rosterId = character.rosterId;
        snapshot(character, &member.character);
        dst->innMembers.push_back(member);
    }

    snapshot(src._autonoteBits, &dst->autonoteBits, tags::reverseBits);
}

void reconstruct(const MM8PartyExtra_MM7 &src, Party *dst) {
    reconstruct(src.fifthCharacter, &dst->pCharacters[4], tags::context(4));
    for (size_t i = 0; i < src.rosterIds.size(); i++)
        dst->pCharacters[i].rosterId = src.rosterIds[i];

    for (const MM8PartyExtraMember_MM7 &member : src.innMembers) {
        Character character;
        reconstruct(member.character, &character, tags::context(-1));
        character.rosterId = member.rosterId;
        dst->mm8Roster.addToInn(std::move(character));
    }

    if (std::ranges::any_of(src.autonoteBits, [](uint8_t byte) { return byte != 0; }))
        reconstruct(src.autonoteBits, &dst->_autonoteBits, tags::reverseBits);
}

void serialize(const MM8PartyExtra_MM7 &src, OutputStream *dst) {
    serialize(src.rosterIds, dst);
    serialize(src.fifthCharacter, dst);
    serialize(src.innMembers, dst);
    serialize(src.autonoteBits, dst);
}

void deserialize(InputStream &src, MM8PartyExtra_MM7 *dst) {
    deserialize(src, &dst->rosterIds);
    deserialize(src, &dst->fifthCharacter);
    deserialize(src, &dst->innMembers);
    if (src.position() < src.size())
        deserialize(src, &dst->autonoteBits);
}

static std::shared_ptr<Party_MM8> g_partyTemplateMM8;

static bool extractPartyTemplate(const Blob &dod) {
    LodReader lodReader(Blob::share(dod), LOD_ALLOW_DUPLICATES);
    if (!lodReader.exists("party.bin"))
        return false;
    Blob partyBlob = lodReader.read("party.bin");
    if (partyBlob.size() != sizeof(Party_MM8))
        return false;
    auto result = std::make_shared<Party_MM8>(); // ~600 KB, kept off the stack.
    deserialize(partyBlob, result.get());
    g_partyTemplateMM8 = std::move(result);
    return true;
}

bool setPartyTemplate_MM8(const Blob &dod) {
    return extractPartyTemplate(dod);
}

void clearPartyTemplate_MM8() {
    g_partyTemplateMM8.reset();
}

bool loadRosterStartItems_MM8(const Blob &newLod) {
    LodReader lodReader(Blob::share(newLod), LOD_ALLOW_DUPLICATES);
    if (!lodReader.exists("party.bin"))
        return false;
    Blob partyBlob = lodReader.read("party.bin");
    if (partyBlob.size() != sizeof(Party_MM8))
        return false;
    auto party = std::make_shared<Party_MM8>(); // ~600 KB, kept off the stack.
    deserialize(partyBlob, party.get());

    std::vector<std::vector<RosterStartItem>> result(party->characters.size());
    for (size_t row = 1; row < party->characters.size(); row++) { // Row 0 is the player's own hero.
        for (const Item_MM7 &src : party->characters[row].inventoryItems) {
            if (src.itemId < std::to_underlying(ITEM_FIRST_VALID) || src.itemId > std::to_underlying(ITEM_LAST_VALID))
                continue;
            RosterStartItem start;
            reconstruct(src, &start.item);
            if (src.equippedSlot >= std::to_underlying(ITEM_SLOT_FIRST_VALID) && src.equippedSlot <= std::to_underlying(ITEM_SLOT_LAST_VALID))
                start.slot = static_cast<ItemSlot>(src.equippedSlot);
            result[row].push_back(std::move(start));
        }
    }
    setRosterStartItemsMm8(std::move(result));
    return true;
}

// Looks for a committed original save: `OE_MM8_PARTY_TEMPLATE` names one, otherwise project data of the working
// directory or of one of its parents is searched.
static std::shared_ptr<Party_MM8> partyTemplateMM8() {
    if (g_partyTemplateMM8)
        return g_partyTemplateMM8;

    namespace fs = std::filesystem;
    std::vector<fs::path> candidates;
    if (const char *env = std::getenv("OE_MM8_PARTY_TEMPLATE"))
        candidates.push_back(env);
    std::error_code ec;
    fs::path dir = fs::current_path(ec);
    for (int i = 0; i < 6 && !ec && !dir.empty(); i++, dir = dir.parent_path())
        candidates.push_back(dir / "saves" / "ep4-pre-combat-daggerwound.dod");
    for (const fs::path &path : candidates) {
        if (fs::is_regular_file(path, ec) && extractPartyTemplate(::fs::read(Path(path.string()))))
            return g_partyTemplateMM8;
    }
    return nullptr;
}

void snapshot(const SaveGame &src, SaveGame_MM7 *dst) {
    dst->partyMM8.reset();
    if (gameType() == GAME_TYPE_MM8) {
        if (std::shared_ptr<Party_MM8> original = partyTemplateMM8()) {
            dst->partyMM8 = std::make_shared<Party_MM8>();
            snapshot(src.party, *original, dst->partyMM8.get());
        }
    }
    snapshot(src.header, &dst->header);
    snapshot(src.party, &dst->party);
    snapshot(src.party, &dst->mm8PartyExtra);
    snapshot(src.eventTimer, &dst->eventTimer);
    snapshot(src.overlays, &dst->overlays);
    snapshot(src.npcData, &dst->npcData);
    snapshot(src.npcGroups, &dst->npcGroups);

    // Share map deltas.
    dst->mapDeltas.clear();
    for (const auto &[key, value] : src.mapDeltas)
        dst->mapDeltas[key] = Blob::share(value);

    // Encode Lloyd's Beacon images from party.
    dst->lloydImages.clear();
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 5; j++) {
            if (!src.party.pCharacters[i].vBeacons[j])
                continue;
            const LloydBeacon &beacon = *src.party.pCharacters[i].vBeacons[j];
            if (beacon.uBeaconTime.isValid() && beacon.image != nullptr)
                dst->lloydImages[{i, j}] = pcx::encode(beacon.image->rgba());
        }
    }

    dst->thumbnail = Blob::share(src.thumbnail);
}

// `forkparty.bin` and `mm8party.bin` hold 16 name characters, the `Party_MM8` record holds 32, and the record's name is
// what the original game shows. Members and Inn heroes take theirs from the record.
static void reconstructFullNames(const Party_MM8 &record, Party *dst) {
    auto isRosterRow = [&](int row) { return row >= 0 && row < static_cast<int>(record.characters.size()); };

    for (int slot = 0; slot < record.numPartyMembers && slot < static_cast<int>(dst->pCharacters.size()); slot++) {
        int row = record.playersIndexes[slot];
        if (isRosterRow(row))
            reconstruct(record.characters[row].name, &dst->pCharacters[slot].name);
    }

    std::vector<int> innRows;
    for (const Character &member : dst->mm8Roster.members())
        if (isRosterRow(member.rosterId))
            innRows.push_back(member.rosterId);
    for (int row : innRows) {
        Character member = dst->mm8Roster.takeFromInn(row);
        reconstruct(record.characters[row].name, &member.name);
        dst->mm8Roster.addToInn(std::move(member));
    }
}

void reconstruct(const SaveGame_MM7 &src, SaveGame *dst) {
    reconstruct(src.header, &dst->header);
    reconstruct(src.party, &dst->party);
    reconstruct(src.mm8PartyExtra, &dst->party);
    if (src.partyMM8)
        reconstructFullNames(*src.partyMM8, &dst->party);
    reconstruct(src.eventTimer, &dst->eventTimer);
    reconstruct(src.overlays, &dst->overlays);
    reconstruct(src.npcData, &dst->npcData);
    reconstruct(src.npcGroups, &dst->npcGroups);

    // Share map deltas.
    dst->mapDeltas.clear();
    for (const auto &[key, value] : src.mapDeltas)
        dst->mapDeltas[key] = Blob::share(value);

    // Decode Lloyd's Beacon images into party.
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 5; j++) {
            if (!dst->party.pCharacters[i].vBeacons[j])
                continue;
            LloydBeacon &beacon = *dst->party.pCharacters[i].vBeacons[j];
            beacon.image = GraphicsImage::Create(pcx::decode(src.lloydImages.at({i, j})));
        }
    }

    dst->thumbnail = Blob::share(src.thumbnail);
}

void serialize(const SaveGame_MM7 &src, Blob *dst) {
    LodInfo lodInfo;
    lodInfo.version = LOD_VERSION_MM7;
    lodInfo.rootName = "chapter";
    lodInfo.description = "newmaps for MMVII";

    BlobOutputStream stream(dst);
    LodWriter lodWriter(&stream, std::move(lodInfo));

    lodWriter.write("header.bin", toBlob(src.header));
    lodWriter.write("party.bin", src.partyMM8 ? toBlob(*src.partyMM8) : toBlob(src.party));
    // The Party_MM8 record cannot hold every character field the fork models, so the fork's own reader takes the
    // party from here when this entry is present. The original game never looks at it.
    if (src.partyMM8)
        lodWriter.write("forkparty.bin", toBlob(src.party));
    lodWriter.write("clock.bin", toBlob(src.eventTimer));
    lodWriter.write("overlay.bin", toBlob(src.overlays));
    lodWriter.write("npcdata.bin", npcDataToBlob(src.npcData, npcDataRecordCount(gameType())));
    lodWriter.write("npcgroup.bin", toBlob(src.npcGroups));

    for (const auto &[name, blob] : src.mapDeltas)
        lodWriter.write(name, blob);

    for (const auto &[key, blob] : src.lloydImages)
        lodWriter.write(fmt::format("lloyd{}{}.pcx", key.first + 1, key.second + 1), blob);

    lodWriter.write("image.pcx", src.thumbnail);

    // MM8-only, optional on read - see `MM8PartyExtra_MM7`'s struct comment. An MM7 save has no such entry.
    if (gameType() == GAME_TYPE_MM8)
        lodWriter.write("mm8party.bin", toBlob(src.mm8PartyExtra));

    // Apparently vanilla had two bugs canceling each other out:
    // 1. Broken binary search implementation when looking up LOD entries.
    // 2. Writing additional duplicate entry at the end of a saves LOD file.
    // Our code doesn't support duplicate entries, so we just add a dummy entry.
    lodWriter.write("z.bin", Blob::fromString("dummy"));

    lodWriter.close();
    stream.close();
}

size_t npcDataRecordCount(GameType type) {
    return type == GAME_TYPE_MM8 ? 551 : 501;
}

Blob npcDataToBlob(const std::array<NPCData_MM7, 551> &npcData, size_t count) {
    assert(count <= npcData.size());
    return Blob::copy(npcData.data(), count * sizeof(NPCData_MM7));
}

void npcDataFromBlob(const Blob &blob, std::array<NPCData_MM7, 551> *npcData) {
    size_t count = blob.size() / sizeof(NPCData_MM7);
    if (blob.size() % sizeof(NPCData_MM7) != 0 || (count != 501 && count != 551))
        throw Exception("Unexpected npcdata.bin size {}, expected 501 or 551 records", blob.size());
    std::memset(npcData->data(), 0, sizeof(*npcData));
    std::memcpy(npcData->data(), blob.data(), blob.size());
}

void deserialize(const Blob &src, SaveGame_MM7 *dst) {
    LodReader lodReader(Blob::share(src), LOD_ALLOW_DUPLICATES);

    deserialize(lodReader.read("header.bin"), &dst->header);
    dst->partyMM8.reset();
    Blob partyBlob = lodReader.read("party.bin");
    if (partyBlob.size() == sizeof(Party_MM8)) {
        // An MM8 `.dod` written by the original game has a party.bin of this (much larger) size that
        // isn't `Party_MM7`-shaped at all (see `Party_MM8`'s struct-level comment) - decode it via
        // its own snapshot type and round-trip through the runtime `Party` to land in `dst->party`,
        // same as every other MM7-format-only field in `SaveGame_MM7`. Branching on the actual blob
        // size rather than `gameType()` matters here: OpenEnroth's writer always emits
        // the smaller `Party_MM7`-shaped party.bin, so both formats can appear under `GAME_TYPE_MM8`.
        auto partyMM8 = std::make_shared<Party_MM8>(); // ~600 KB, kept off the stack.
        deserialize(partyBlob, partyMM8.get());
        Party party;
        reconstruct(*partyMM8, &party);
        snapshot(party, &dst->party);
        g_partyTemplateMM8 = partyMM8;
        dst->partyMM8 = std::move(partyMM8);
        if (lodReader.exists("forkparty.bin"))
            deserialize(lodReader.read("forkparty.bin"), &dst->party);
    } else {
        deserialize(partyBlob, &dst->party);
    }
    deserialize(lodReader.read("clock.bin"), &dst->eventTimer);
    deserialize(lodReader.read("overlay.bin"), &dst->overlays);
    npcDataFromBlob(lodReader.read("npcdata.bin"), &dst->npcData);
    deserialize(lodReader.read("npcgroup.bin"), &dst->npcGroups);

    dst->mapDeltas.clear();
    for (const std::string &name : lodReader.ls())
        if (name.ends_with(".ddm") || name.ends_with(".dlv"))
            dst->mapDeltas[name] = lodReader.read(name);

    dst->lloydImages.clear();
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 5; j++) {
            std::string name = fmt::format("lloyd{}{}.pcx", i + 1, j + 1);
            if (lodReader.exists(name))
                dst->lloydImages[{i, j}] = lodReader.read(name);
        }
    }

    dst->thumbnail = lodReader.read("image.pcx");

    // Absent in MM7 saves, original MM8 `.dod` files and older OpenEnroth MM8 saves. Reset to empty,
    // so `reconstruct()` sees "no 5th character, no bench".
    dst->mm8PartyExtra = MM8PartyExtra_MM7{};
    if (lodReader.exists("mm8party.bin"))
        deserialize(lodReader.read("mm8party.bin"), &dst->mm8PartyExtra);
}

void reconstruct(const SaveGameLite_MM7 &src, SaveGameLite *dst) {
    reconstruct(src.header, &dst->header);
    dst->thumbnail = Blob::share(src.thumbnail);
}

void deserialize(const Blob &src, SaveGameLite_MM7 *dst) {
    LodReader lodReader(Blob::share(src), LOD_ALLOW_DUPLICATES);
    deserialize(lodReader.read("header.bin"), &dst->header);
    dst->thumbnail = lodReader.read("image.pcx");
}

void reconstruct(const SpriteFrameTable_MM7 &src, SpriteFrameTable *dst) {
    reconstruct(src.frames, &dst->pSpriteSFrames);
    reconstruct(src.eframes, &dst->pSpriteEFrames);
}

void deserialize(InputStream &src, SpriteFrameTable_MM7 *dst) {
    deserialize(src, &dst->frameCount);
    deserialize(src, &dst->eframeCount);
    deserialize(src, &dst->frames, tags::presized(dst->frameCount));
    deserialize(src, &dst->eframes, tags::presized(dst->eframeCount));
}
