// SPDX-License-Identifier: MIT
// Part of the MM8 player program (project notes): the engine in serve mode, player-level commands only.
// Recast/Detour navmesh planner - see NavMeshPlanner.h.
#include "NavMeshPlanner.h"

#include <fmt/format.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "Recast.h"
#include "DetourCommon.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "DetourNavMeshQuery.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Collisions.h"
#include "ScenarioReplay.h"

using namespace mm8replay;  // NOLINT

bool g_navForceJump = false;

namespace navmesh {

namespace {

const Params kParams;
constexpr float kMaxJumpUp = 72.0f;  // tallest riser an off-mesh jump link may climb (the engine probe verifies each link)

inline void toRc(const Vec3f &p, float *o) { o[0] = p.x; o[1] = p.z; o[2] = -p.y; }
inline Vec3f fromRc(const float *o) { return Vec3f(o[0], -o[2], o[1]); }

constexpr unsigned short kWaterFlag = 0x8;  // poly flag of a water polygon (a dry-only query excludes it)
constexpr unsigned short kHazardFlag = 0x10;  // poly flag of a polygon a hazard disc covers, for one path query
enum : unsigned char { AREA_GROUND = 1, AREA_LAVA = 2, AREA_WATER = 3, AREA_DROP = 4, AREA_TRIGGER = 5, AREA_DROP_HURT = 6, AREA_REFUSED = 7, AREA_STEEP = 8 };

// the engine does not let the party step up onto a terrain triangle whose corners span more than 512 units of height
// (`OutdoorTerrain::isSlopeTooHighByPos`, Collisions.cpp), and lets it walk down one. Recast's 45 degree gate keeps many of them.
// In the player's mesh those triangles are polygons of their own, AREA_STEEP, and a climb over one costs as a refused polygon does.
// ponytail: the player's party only. The quest cards were proven on the mesh without them, and a route that moves by a unit
// re-rolls a long card's fights. Upgrade = re-prove the corpus on this mesh for every party.
static bool steepTerrainIsItsOwnArea() { return uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && playersParty(); }

// the engine-faithful terrain slope handling (see filterLedgeSpansKeepSlopes) is applied to the Alvar SW terrace->ramp
// strip only. ponytail: anywhere else it shifts routes by ~1 unit, which re-rolls the fights of long card replays (stair/BD6
// fixtures; destroy-skeleton-transformer's 34k-unit Alvar walk to the Profit House, red at step 131 once its route moved); the
// box is the terrace strip + ramp foot (lattice edge #73 and its neighbours). Widen per region as each is re-proved.
static bool faithfulTerrainAt(float x, float y) {
    return engine->_currentLoadedMapId == MAP_MM8_ALVAR && x > -19200.0f && x < -17400.0f && y > 0.0f && y < 3000.0f;
}

struct Soup {
    std::vector<float> v;
    std::vector<int> t;
    std::vector<unsigned char> area;
    std::vector<unsigned char> terrainSlope;  // per tri: 0 = not terrain (Recast judges the slope), 1 = engine-walkable terrain, 2 = engine-refused terrain
    std::vector<std::array<float, 6>> triggers;  // pressure-plate faces (Recast bmin xyz, bmax xyz)
    float bmin[3] = {1e30f, 1e30f, 1e30f}, bmax[3] = {-1e30f, -1e30f, -1e30f};
    // 2D bucket grid over Recast XZ for segment tests / per-tile triangle selection
    float cell = 256.0f;
    int gw = 0, gh = 0;
    std::vector<std::vector<int>> buckets;

    int addVert(const Vec3f &p) {
        float r[3]; toRc(p, r);
        for (int k = 0; k < 3; k++) {
            bmin[k] = std::min(bmin[k], r[k]);
            bmax[k] = std::max(bmax[k], r[k]);
        }
        v.insert(v.end(), r, r + 3);
        return static_cast<int>(v.size() / 3 - 1);
    }
    void addPoly(const std::vector<Vec3f> &P, const Vec3f &normal, unsigned char a) {
        std::vector<Vec3f> Q;
        for (size_t i = 0; i < P.size(); i++)
            if (Q.empty() || (P[i] - Q.back()).length() > 0.01f)
                Q.push_back(P[i]);
        while (Q.size() > 1 && (Q.front() - Q.back()).length() <= 0.01f) Q.pop_back();
        if (Q.size() < 3) return;
        int base = addVert(Q[0]);
        for (size_t i = 1; i < Q.size(); i++) addVert(Q[i]);
        for (size_t k = 1; k + 1 < Q.size(); k++) {
            int i0 = 0, i1 = static_cast<int>(k), i2 = static_cast<int>(k + 1);
            Vec3f c = cross(Q[i1] - Q[i0], Q[i2] - Q[i0]);
            if (dot(c, normal) < 0) std::swap(i1, i2);
            t.push_back(base + i0); t.push_back(base + i1); t.push_back(base + i2);
            area.push_back(a);
            terrainSlope.push_back(0);
        }
    }
    void addTrigger(const std::vector<Vec3f> &P, float pad) {
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        for (const Vec3f &v : P) {
            float r[3]; toRc(v, r);
            for (int k = 0; k < 3; k++) {
                lo[k] = std::min(lo[k], r[k]);
                hi[k] = std::max(hi[k], r[k]);
            }
        }
        triggers.push_back({lo[0] - pad, lo[1] - 32, lo[2] - pad, hi[0] + pad, hi[1] + 96, hi[2] + pad});
    }
    // A decoration the engine collides with (`CollideWithDecoration`): an octagonal prism of its radius and height,
    // solid, its cap never walkable.
    void addCylinder(const Vec3f &c, float radius, float height) {
        constexpr int kSides = 8;
        std::vector<Vec3f> ring;
        for (int i = 0; i < kSides; i++) {
            float a = 6.2831853f * i / kSides;
            ring.push_back(Vec3f(c.x + std::cos(a) * radius, c.y + std::sin(a) * radius, c.z));
        }
        for (int i = 0; i < kSides; i++) {
            Vec3f a = ring[i], b = ring[(i + 1) % kSides];
            Vec3f out = Vec3f((a.x + b.x) / 2 - c.x, (a.y + b.y) / 2 - c.y, 0);
            addPoly({a, b, b + Vec3f(0, 0, height), a + Vec3f(0, 0, height)}, out, 0);
        }
        std::vector<Vec3f> cap;
        for (const Vec3f &v : ring) cap.push_back(v + Vec3f(0, 0, height));
        addPoly(cap, Vec3f(0, 0, 1), 0);
    }
    void buildBuckets() {
        gw = static_cast<int>((bmax[0] - bmin[0]) / cell) + 1;
        gh = static_cast<int>((bmax[2] - bmin[2]) / cell) + 1;
        buckets.assign(static_cast<size_t>(gw) * gh, {});
        for (size_t i = 0; i < t.size() / 3; i++) {
            float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
            for (int j = 0; j < 3; j++) {
                const float *p = &v[t[i * 3 + j] * 3];
                lo[0] = std::min(lo[0], p[0]); hi[0] = std::max(hi[0], p[0]);
                lo[1] = std::min(lo[1], p[2]); hi[1] = std::max(hi[1], p[2]);
            }
            int x0 = std::clamp(static_cast<int>((lo[0] - bmin[0]) / cell), 0, gw - 1), x1 = std::clamp(static_cast<int>((hi[0] - bmin[0]) / cell), 0, gw - 1);
            int z0 = std::clamp(static_cast<int>((lo[1] - bmin[2]) / cell), 0, gh - 1), z1 = std::clamp(static_cast<int>((hi[1] - bmin[2]) / cell), 0, gh - 1);
            for (int z = z0; z <= z1; z++)
                for (int x = x0; x <= x1; x++)
                    buckets[static_cast<size_t>(z) * gw + x].push_back(static_cast<int>(i));
        }
    }
    template<class F> void forTrisInRect(float x0, float z0, float x1, float z1, F &&f) const {
        int bx0 = std::clamp(static_cast<int>((x0 - bmin[0]) / cell), 0, gw - 1), bx1 = std::clamp(static_cast<int>((x1 - bmin[0]) / cell), 0, gw - 1);
        int bz0 = std::clamp(static_cast<int>((z0 - bmin[2]) / cell), 0, gh - 1), bz1 = std::clamp(static_cast<int>((z1 - bmin[2]) / cell), 0, gh - 1);
        static thread_local std::vector<int> stamp; static thread_local int gen = 0;
        if (stamp.size() < t.size() / 3) stamp.assign(t.size() / 3, 0);
        gen++;
        for (int z = bz0; z <= bz1; z++)
            for (int x = bx0; x <= bx1; x++)
                for (int ti : buckets[static_cast<size_t>(z) * gw + x])
                    if (stamp[ti] != gen) {
                        stamp[ti] = gen;
                        f(ti);
                    }
    }
};

// Same predicate `openIndoorDoorIfClosed` uses: a face whose event's first door action opens this door, with no
// condition in front of it. Both arms judge doors by the identical rule.
bool doorHasPlainOpener(uint32_t doorId, const BBoxf *within = nullptr) {
    for (const BLVFace &f : pIndoor->faces) {
        const BBoxf &b = f.boundingBox;
        if (within && !(b.x1 <= within->x2 && b.x2 >= within->x1 && b.y1 <= within->y2 && b.y2 >= within->y1 && b.z1 <= within->z2 && b.z2 >= within->z1)) continue;
        if (!f.eventId || !engine->_localEventMap.hasEvent(f.eventId)) continue;
        for (const EvtInstruction &ins : engine->_localEventMap.function(f.eventId)) {
            if (ins.opcode == EVENT_ChangeDoorState) {
                if (ins.data.door_descr.door_id == static_cast<int>(doorId) &&
                    (ins.data.door_descr.door_action == DOOR_ACTION_OPEN || ins.data.door_descr.door_action == DOOR_ACTION_TRIGGER))
                    return true;
                continue;
            }
            break;
        }
    }
    return false;
}

// candidate (c)+(b): a closed door is "ours to open" (meshed OPEN / listed on the route) if the party has NOT
// triggered it yet (timeSinceTriggered==0: a map-initial closed door the executor opens via its remote opener, e.g. Barbarian
// Fortress door 1), or if its plain opener is within bump reach (an opener face overlapping the door's padded extent, as
// d19's lift car, which re-closes after the party's own press). d12 door 3, pressed from the ev14 button and then walked
// over in its displaced state, is neither: re-inflating it, or re-firing ev14 to "open" it, shut it again.
bool doorBumpOpenable(const BLVDoor &d) {
    BBoxf reach = pIndoor->faces[d.pFaceIDs[0]].boundingBox;
    for (int j = 0; j < d.numFaces; ++j) reach = reach | pIndoor->faces[d.pFaceIDs[j]].boundingBox;
    for (int j = 0; j < d.numVertices; ++j) {
        Vec3f o = d.offsets[j];
        reach = reach | BBoxf::forPoints(o, o);
    }
    const float pad = 128;
    reach.x1 -= pad; reach.y1 -= pad; reach.z1 -= pad; reach.x2 += pad; reach.y2 += pad; reach.z2 += pad;
    return doorHasPlainOpener(d.doorId, &reach) || (d.timeSinceTriggered.ticks() == 0 && doorHasPlainOpener(d.doorId));
}

// The extent of a door's slab as it stands. the door's vertex list can be only its rim (m16 door 5: four vertices, all
// z 160) while its slab faces stand floor to ceiling (z -229..165) - a route through the slab at floor level then never "hit" a
// vertex-only box and the door was never flagged. The faces' own boxes cover the whole slab.
struct DoorBox { float x1, x2, y1, y2, z1, z2; };
DoorBox doorBox(const BLVDoor &d, bool withFaces = true) {
    DoorBox bb{1e30f, -1e30f, 1e30f, -1e30f, 1e30f, -1e30f};
    for (int j = 0; j < d.numVertices; j++) {
        const Vec3f &v = pIndoor->vertices[d.pVertexIDs[j]];
        bb.x1 = std::min(bb.x1, v.x); bb.x2 = std::max(bb.x2, v.x); bb.y1 = std::min(bb.y1, v.y);
        bb.y2 = std::max(bb.y2, v.y); bb.z1 = std::min(bb.z1, v.z); bb.z2 = std::max(bb.z2, v.z);
    }
    for (int j = 0; withFaces && j < d.numFaces; j++) {
        const BBoxf &fb = pIndoor->faces[d.pFaceIDs[j]].boundingBox;
        bb.x1 = std::min(bb.x1, fb.x1); bb.x2 = std::max(bb.x2, fb.x2); bb.y1 = std::min(bb.y1, fb.y1);
        bb.y2 = std::max(bb.y2, fb.y2); bb.z1 = std::min(bb.z1, fb.z1); bb.z2 = std::max(bb.z2, fb.z2);
    }
    return bb;
}

// a door carrying an up-facing face wider than a wall slab's cap (> 64 u both ways) is a deck the party stands on, a car.
bool doorHasDeck(const BLVDoor &d) {
    for (int j = 0; j < d.numFaces; ++j) {
        const BLVFace &f = pIndoor->faces[d.pFaceIDs[j]];
        if (f.facePlane.normal.z > 0.5f && f.boundingBox.x2 - f.boundingBox.x1 > 64.0f && f.boundingBox.y2 - f.boundingBox.y1 > 64.0f) return true;
    }
    return false;
}

// A lift car travels vertically and carries a deck face; a sliding wall door (Troll Tomb's ~60 of them: moves in x or y, and its
// top cap is also an up-facing face) is not one - calling it a car meshed every triggered tomb door CLOSED, so the
// walk to event 131 planned through walls the executor would have bump-opened (seg 2 GAP step 6).
bool doorIsLiftCar(const BLVDoor &d) {
    if (std::abs(d.direction.z) <= std::max(std::abs(d.direction.x), std::abs(d.direction.y))) return false;
    for (int j = 0; j < d.numFaces; ++j)
        if (pIndoor->faces[d.pFaceIDs[j]].facePlane.normal.z > 0.5f) return true;
    return false;
}

Soup collectLevel(std::string *what) {
    Soup s;
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        // A closed door the party can open itself (plain opener) is meshed OPEN: the executor opens it on the
        // bump, exactly as the old planner's route does. A door with no plain opener stays as it stands.
        std::vector<Vec3f> verts = pIndoor->vertices;
        for (const BLVDoor &d : pIndoor->doors) {
            if (d.numVertices == 0 || d.state == DOOR_OPEN || d.state == DOOR_OPENING) continue;
            if (!doorBumpOpenable(d)) continue;
            // a lift car (a door with an up-facing deck face) the party already triggered rests where its ride
            // left it - D31's car 71 lowered to z -878 still has its own opener face overlapping it, which made it
            // "bump-openable" and re-inflated it to the raised z 128, so the party standing on the lowered deck was off the mesh.
            if (d.timeSinceTriggered.ticks() != 0 && doorIsLiftCar(d)) continue;
            for (int j = 0; j < d.numVertices; ++j)  // BLV_UpdateDoorGeometry at distance 0 == open
                verts[d.pVertexIDs[j]] = d.offsets[j];
        }
        // A wall lying in a portal's plane, inside the portal's opening, belongs to a neighbouring sector: the
        // engine collides per sector and walks the party through the portal (measured: d20's maze portal 1032 is
        // covered by sector 23's walls 1006/1030; 157 such faces on 16 levels). It is not an obstacle here.
        struct PortalPlane { Vec3f n, v0, lo, hi; };
        std::vector<PortalPlane> portals;
        for (const BLVFace &f : pIndoor->faces) {
            if (!f.isPortal() || f.vertexIds.empty()) continue;
            PortalPlane pp{f.facePlane.normal, verts[f.vertexIds[0]], Vec3f(1e30f, 1e30f, 1e30f), Vec3f(-1e30f, -1e30f, -1e30f)};
            for (int16_t id : f.vertexIds) {
                const Vec3f &v = verts[id];
                pp.lo = Vec3f(std::min(pp.lo.x, v.x), std::min(pp.lo.y, v.y), std::min(pp.lo.z, v.z));
                pp.hi = Vec3f(std::max(pp.hi.x, v.x), std::max(pp.hi.y, v.y), std::max(pp.hi.z, v.z));
            }
            portals.push_back(pp);
        }
        auto coversPortal = [&](const BLVFace &f) {
            if (f.polygonType != POLYGON_VerticalWall || f.vertexIds.empty()) return false;
            for (const PortalPlane &pp : portals) {
                if (std::fabs(std::fabs(dot(pp.n, f.facePlane.normal)) - 1.0f) > 1e-3f) continue;
                bool inside = true;
                for (int16_t id : f.vertexIds) {
                    const Vec3f &v = verts[id];
                    if (std::fabs(dot(pp.n, v - pp.v0)) > 2.0f || v.x < pp.lo.x - 2 || v.x > pp.hi.x + 2 || v.y < pp.lo.y - 2 ||
                        v.y > pp.hi.y + 2 || v.z < pp.lo.z - 2 || v.z > pp.hi.z + 2) { inside = false; break; }
                }
                if (inside) return true;
            }
            return false;
        };
        for (const BLVFace &f : pIndoor->faces) {
            if (f.isPortal() || f.Ethereal() || coversPortal(f)) continue;
            // a floor tile whose event throws the party back inside this map (Church of Eep d46 ev451) is a hole in the
            // walkable mesh, not ground - Recast's own radius erosion then keeps routes a body's width off its edge.
            if (f.facePlane.normal.z > 0.5f && eventIsSameMapTeleport(f.eventId)) continue;
            std::vector<Vec3f> P;
            for (int id : f.vertexIds) P.push_back(verts[id]);
            unsigned char a = (f.attributes & FACE_IsLava) ? AREA_LAVA : f.isFluid() ? AREA_WATER : AREA_GROUND;
            const size_t trisBefore = s.terrainSlope.size();
            s.addPoly(P, f.facePlane.normal, a);
            // a ramp the engine climbs by per-face exemption is ground whatever Recast's 45-degree gate says of its normal.
            if (IsIndoorFaceSlopeExempt(engine->_currentLoadedMapId, static_cast<int>(&f - pIndoor->faces.data()), f))
                std::fill(s.terrainSlope.begin() + trisBefore, s.terrainSlope.end(), static_cast<unsigned char>(1));
            // Indoors a plate is often the point (a floor button, a lift): stepped on like the old walker does.
        }
        *what = "indoor";
    } else {
        const OutdoorTerrain &T = pOutdoor->pTerrain;
        for (int y = 0; y < 127; y++) {
            for (int x = 0; x < 127; x++) {
                auto gv = [&](int gx, int gy) { Vec3i vi = T.vertexByGridUnsafe(Pointi(gx, gy)); return Vec3f(vi.x, vi.y, vi.z); };
                Vec3f v00 = gv(x, y), v10 = gv(x + 1, y), v01 = gv(x, y + 1), v11 = gv(x + 1, y + 1);
                // Measured 2026-09-27: the engine has no floor for the party beyond +-22528 on either axis
                // (engineProbeMove noFloor, walks stop at exactly 22528) - the playable world ends there.
                const bool faithfulTerrain = faithfulTerrainAt(v00.x, v00.y);
                constexpr float kWorldEdge = 22528.0f;
                if (std::max({std::fabs(v00.x), std::fabs(v11.x), std::fabs(v00.y), std::fabs(v11.y)}) > kWorldEdge) continue;
                unsigned char a = T.isWaterByGrid(Pointi(x, y)) ? AREA_WATER : AREA_GROUND;
                // terrain slope is the engine's own rule (isSlopeTooHighByPos: the triangle's z range > 512), not
                // Recast's 45 deg normal test - the two disagree on both sides of the cell diagonal (measured: the Alvar SW
                // terrace strip is a 41 deg walkable slope; the east flank at x~-7600 is engine-refused but < 45 deg).
                auto steep = [](const Vec3f &p, const Vec3f &q, const Vec3f &r) { return std::max({p.z, q.z, r.z}) - std::min({p.z, q.z, r.z}) > 512.0f; };
                auto areaOf = [&](bool isSteep) { return isSteep && a == AREA_GROUND && steepTerrainIsItsOwnArea() ? static_cast<unsigned char>(AREA_STEEP) : a; };
                // In the player's mesh the engine's rule keeps every triangle the engine walks, and Recast's gate is left to
                // judge the ones the engine walks down only.
                auto slopeOf = [&](bool isSteep) -> unsigned char { return steepTerrainIsItsOwnArea() ? !isSteep : faithfulTerrain ? (isSteep ? 2 : 1) : 0; };
                s.addPoly({v00, v01, v11}, Vec3f(0, 0, 1), areaOf(steep(v00, v01, v11)));
                s.terrainSlope.back() = slopeOf(steep(v00, v01, v11));
                s.addPoly({v00, v11, v10}, Vec3f(0, 0, 1), areaOf(steep(v00, v11, v10)));
                s.terrainSlope.back() = slopeOf(steep(v00, v11, v10));
            }
        }
        for (const BSPModel &m : pOutdoor->pBModels) {
            for (const BLVFace &f : bmodelFaces(m)) {
                if (f.isPortal() || f.Ethereal()) continue;
                std::vector<Vec3f> P;
                for (int id : f.vertexIds) P.push_back(pOutdoor->vertices[id]);
                unsigned char a = (f.attributes & FACE_IsLava) ? AREA_LAVA : f.isFluid() ? AREA_WATER : AREA_GROUND;
                s.addPoly(P, f.facePlane.normal, a);
                if (f.Pressure_Plate() && f.eventId) s.addTrigger(P, 40.0f);  // old planner's pad margin
            }
        }
        *what = "outdoor";
    }
    // Only the decorations the engine actually collides with: indoors those listed by a sector
    // (`CollideIndoorWithDecorations`), outdoors those in the grid's pFaceIDLIST (`CollideOutdoorWithDecorations`).
    std::vector<char> collides(pLevelDecorations.size(), 0);
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        for (const BLVSector &sec : pIndoor->sectors)
            for (uint16_t id : sec.decorationIds)
                if (id < collides.size()) collides[id] = 1;
    } else {
        for (const Pid &pid : pOutdoor->pFaceIDLIST)
            if (pid && pid.type() == OBJECT_Decoration && static_cast<size_t>(pid.id()) < collides.size()) collides[pid.id()] = 1;
    }
    for (size_t di = 0; di < pLevelDecorations.size(); di++) {
        const LevelDecoration &d = pLevelDecorations[di];
        if (!collides[di] || (d.uFlags & LEVEL_DECORATION_INVISIBLE)) continue;
        const DecorationData *desc = pDecorationTable->decoration(d.uDecorationDescID);
        if (!desc || desc->canMoveThrough() || desc->uRadius <= 0 || desc->uDecorationHeight <= 0) continue;
        {
            // The engine is the judge: walk straight through its centre along both axes. If the party gets through
            // either way, this decoration does not stop the party here (hung above the floor, sunk below it, ...).
            float r = static_cast<float>(desc->uRadius) + 90.0f;
            bool stops = true;
            for (int axis = 0; axis < 2 && stops; axis++) {
                Vec3f dir = axis == 0 ? Vec3f(1, 0, 0) : Vec3f(0, 1, 0);
                Vec3f a = d.vPosition - dir * r, b = d.vPosition + dir * r;
                a.z = floorUnderPoint(Vec3f(a.x, a.y, d.vPosition.z + 64.0f));
                EngineMoveProbe pr = engineProbeMove(a, b, 2 * r, false, true);
                if (!pr.noFloor && pr.traveled >= 1.8f * r) stops = false;
            }
            if (!stops) continue;
        }
        s.addCylinder(d.vPosition, static_cast<float>(desc->uRadius), static_cast<float>(desc->uDecorationHeight));
    }
    s.buildBuckets();
    return s;
}

bool g_dryMesh = false;

std::string currentKey() {
    std::string key = fmt::format("{}{}{}", static_cast<int>(engine->_currentLoadedMapId), g_dryMesh ? "w" : "", steepTerrainIsItsOwnArea() ? "s" : "");
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        key += ":";
        for (const BLVDoor &d : pIndoor->doors) {
            if (d.numVertices == 0) continue;
            // A door still moving is its own state: a mesh built mid-animation must be rebuilt once it settles.
            key += d.state == DOOR_OPEN ? 'o' : d.state == DOOR_CLOSED ? 'c' : d.state == DOOR_OPENING ? 'O' : 'C';
        }
    }
    key += fmt::format("|{}/{}/{}/{}/{}/{}", kParams.cs, kParams.csOutdoor, kParams.ch, kParams.climb, kParams.slopeDeg, kParams.maxDrop);
    return key;
}

struct Built {
    std::vector<char> linkJump;
    std::vector<std::pair<dtPolyRef, unsigned char>> refused;  // poly, its own area before the refusal
    std::string key;
    Soup soup;
    dtNavMesh *nav = nullptr;
    dtNavMeshQuery *query = nullptr;
    BuildInfo info;
    ~Built() {
        if (query) dtFreeNavMeshQuery(query);
        if (nav) dtFreeNavMesh(nav);
    }
};
std::unique_ptr<Built> g_built;

struct Ctx : rcContext {
    void doLog(const rcLogCategory c, const char *m, const int) override {
        if (c == RC_LOG_ERROR) MM_INFO("[NavMesh] recast: {}", m);
    }
};

struct OffMesh {
    std::vector<float> v, r;
    std::vector<unsigned char> dir, area;
    std::vector<unsigned short> flags;
    std::vector<unsigned int> id;
    std::vector<char> jump;  // by userId-1: the engine needed a jump to take this link
    int count() const { return static_cast<int>(r.size()); }
};

// Recast's rcFilterLedgeSpans with its steep-slope arm judged by the 45 deg gate instead of walkableClimb.
// That arm ("the neighbour floors differ by more than walkableClimb, so this is a steep slope") is a gradient test: on a
// 24-unit voxel grid it drops every slope steeper than ~39.8 deg (2 * 24 * tan > 40) - measured: the only thing dropping
// the Alvar SW terrace->ramp strip, a 41 deg slope the engine walks - although rcMarkWalkableTriangles already gates
// slope at `slopeDeg`. `slopeRange` is that gate in voxels (2 * cs * tan(slopeDeg) / ch). The drop arm (a neighbour
// lower than walkableClimb, a real ledge) is unchanged. Indoor levels keep the stock filter.
void filterLedgeSpansKeepSlopes(const int walkableHeight, const int walkableClimb, const int slopeRange, rcHeightfield &hf) {
    const int xs = hf.width, zs = hf.height, kMax = RC_SPAN_MAX_HEIGHT;
    for (int z = 0; z < zs; ++z) {
        for (int x = 0; x < xs; ++x) {
            for (rcSpan *span = hf.spans[x + z * xs]; span; span = span->next) {
                if (span->area == RC_NULL_AREA) continue;
                const int floor = static_cast<int>(span->smax);
                const int ceiling = span->next ? static_cast<int>(span->next->smin) : kMax;
                int lowestDiff = kMax, lowestTrav = floor, highestTrav = floor;
                for (int dir = 0; dir < 4; ++dir) {
                    const int nx = x + rcGetDirOffsetX(dir), nz = z + rcGetDirOffsetY(dir);
                    if (nx < 0 || nz < 0 || nx >= xs || nz >= zs) {
                        lowestDiff = -walkableClimb - 1;
                        break;
                    }
                    const rcSpan *ns = hf.spans[nx + nz * xs];
                    int nCeiling = ns ? static_cast<int>(ns->smin) : kMax;
                    if (std::min(ceiling, nCeiling) - floor >= walkableHeight) {
                        lowestDiff = -walkableClimb - 1;
                        break;
                    }
                    for (; ns; ns = ns->next) {
                        const int nFloor = static_cast<int>(ns->smax);
                        nCeiling = ns->next ? static_cast<int>(ns->next->smin) : kMax;
                        if (std::min(ceiling, nCeiling) - std::max(floor, nFloor) < walkableHeight) continue;
                        lowestDiff = std::min(lowestDiff, nFloor - floor);
                        if (std::abs(nFloor - floor) <= walkableClimb) {
                            lowestTrav = std::min(lowestTrav, nFloor);
                            highestTrav = std::max(highestTrav, nFloor);
                        } else if (nFloor - floor < -walkableClimb) {
                            break;
                        }
                    }
                }
                if (lowestDiff < -walkableClimb || highestTrav - lowestTrav > slopeRange) span->area = RC_NULL_AREA;
            }
        }
    }
}

// Recast rasterises a flat floor as a span at least one cell thick, so the voxel gap between a floor and the ceiling above
// it understates the real gap by up to one cell - an exact-192 gap (Barbarian Fortress's entrance stair: tread z 320, ceiling z 512,
// the way to the door-1 lever) quantises to walkableHeight-1 and the stock filters sever a stair the engine lets the party climb.
// A walkable span whose voxel clearance is walkableHeight-1 gets the exact check instead: the real floor and ceiling height over the
// cell, from the level's own triangles. If the true gap is `height` (the engine's party height, to the unit) the ceiling above the
// span is raised one cell (smin + 1), and so is the same lintel over a neighbouring column, so every stock filter and the compact
// heightfield's neighbour connections see the clearance the engine sees; floors never move, so no climb verdict changes.
// ponytail: only the exact-height case. A gap a few units taller also quantises to walkableHeight-1 on an unlucky grid phase and
// is refused today; admitting it moved the walker onto stairs it cannot climb (WalkLegContactOnStairFaceClimbs), so it is left as is.
// Every other span is untouched. Indoor levels only.
float triHeightAt(const float *v, const int *t, float x, float z, bool &inside) {
    const float *a = v + t[0] * 3, *b = v + t[1] * 3, *c = v + t[2] * 3;
    const float d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
    inside = false;
    if (std::abs(d) < 1e-6f) return 0;
    const float l1 = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / d;
    const float l2 = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / d;
    const float l3 = 1 - l1 - l2;
    inside = l1 >= -1e-4f && l2 >= -1e-4f && l3 >= -1e-4f;
    return l1 * a[1] + l2 * b[1] + l3 * c[1];
}

void liftExactClearanceSpans(const rcConfig &cfg, const float *v, const std::vector<int> &tris, const float height, rcHeightfield &hf) {
    const float ch = hf.ch, cs = hf.cs;
    struct Lifted { int x, z, oldCeil; };
    std::vector<Lifted> lifted;
    for (int z = 0; z < hf.height; ++z) {
        for (int x = 0; x < hf.width; ++x) {
            for (rcSpan *span = hf.spans[x + z * hf.width]; span; span = span->next) {
                if (span->area == RC_NULL_AREA || !span->next) continue;
                const int quantised = static_cast<int>(span->next->smin) - static_cast<int>(span->smax);
                if (quantised >= cfg.walkableHeight || quantised < cfg.walkableHeight - 1) continue;
                const float fLo = hf.bmin[1] + span->smin * ch - 1e-2f, fHi = hf.bmin[1] + span->smax * ch + 1e-2f;
                const float cLo = hf.bmin[1] + span->next->smin * ch - 1e-2f, cHi = hf.bmin[1] + span->next->smax * ch + 1e-2f;
                // Highest floor and lowest ceiling over the cell: the party's body (radius 37) is wider than a cell, so the
                // tightest gap anywhere in it is the one that counts.
                float floorY = -1e30f, ceilY = 1e30f;
                for (int sz = 0; sz < 3; ++sz) {
                    for (int sx = 0; sx < 3; ++sx) {
                        const float px = hf.bmin[0] + (x + (sx + 0.5f) / 3) * cs, pz = hf.bmin[2] + (z + (sz + 0.5f) / 3) * cs;
                        for (size_t i = 0; i + 2 < tris.size(); i += 3) {
                            bool inside;
                            const float y = triHeightAt(v, &tris[i], px, pz, inside);
                            if (!inside) continue;
                            if (y >= fLo && y <= fHi) floorY = std::max(floorY, y);
                            else if (y >= cLo && y <= cHi) ceilY = std::min(ceilY, y);
                        }
                    }
                }
                // A vertical face (a wall or a lintel) has no height at a point; its lowest vertex is what hangs over the cell.
                const float x0 = hf.bmin[0] + x * cs, z0 = hf.bmin[2] + z * cs;
                for (size_t i = 0; i + 2 < tris.size(); i += 3) {
                    const float *a = v + tris[i] * 3, *b = v + tris[i + 1] * 3, *c = v + tris[i + 2] * 3;
                    if (std::abs((b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])) >= 1e-6f) continue;
                    const float yMin = std::min({a[1], b[1], c[1]});
                    if (yMin < cLo || yMin > cHi) continue;
                    if (std::max({a[0], b[0], c[0]}) < x0 || std::min({a[0], b[0], c[0]}) > x0 + cs ||
                        std::max({a[2], b[2], c[2]}) < z0 || std::min({a[2], b[2], c[2]}) > z0 + cs) continue;
                    ceilY = std::min(ceilY, yMin);
                }
                if (floorY < -1e29f || ceilY > 1e29f || ceilY - floorY < height - 1e-2f || ceilY - floorY >= height + 1.0f) continue;
                const int oldCeil = static_cast<int>(span->next->smin);
                if (oldCeil >= static_cast<int>(span->next->smax)) continue;
                span->next->smin = span->next->smin + 1;
                lifted.push_back({x, z, oldCeil});
            }
        }
    }
    // The compact heightfield connects two neighbours only if min(ceilings) - max(floors) >= walkableHeight, so the same lintel
    // over a neighbouring column (the lower tread beside the stair's top step) is raised with it; floors never move.
    for (const auto &[x, z, oldCeil] : lifted) {
        for (int dir = 0; dir < 4; ++dir) {
            const int nx = x + rcGetDirOffsetX(dir), nz = z + rcGetDirOffsetY(dir);
            if (nx < 0 || nz < 0 || nx >= hf.width || nz >= hf.height) continue;
            for (rcSpan *n = hf.spans[nx + nz * hf.width]; n; n = n->next)
                if (n->area != RC_NULL_AREA && n->next && static_cast<int>(n->next->smin) == oldCeil && n->next->smin < n->next->smax)
                    n->next->smin = n->next->smin + 1;
        }
    }
}

// Castle of Fire's z 448 stepping-stone catwalk (sector 4 faces 243-256) joins its stones across 71..100 u shared edges
// (250 -> 251 is 96 u at x 1312, 252 -> 251 is 71 u at (1568,2112)-(1536,2048), 253/254/255 are ~100 u); radius 37 / cs 12 erodes 48 u per
// side, so every neck closes and the whole upper level falls off the mesh - the party can never walk back from the ev11 stand to the
// door-71 column room. Retail checks the party's collision radius against walls, not against a floor-to-floor edge, so inside these
// boxes (game x1,y1,x2,y2,z1,z2) the walkable radius is only `exemptRadiusCells`. Every other cell, and every other level, erodes as before.
// The box stops at x 560: the arrival -> ev11 route (W-T17F2) uses the west ring, and eroding less there re-routes it into fight_budget.
// ponytail: a hand-placed box, like faithfulTerrainAt; the general form is a per-neck exemption found from the face graph.
constexpr int kExemptRadiusCells = 1;
const std::vector<std::array<float, 6>> &erosionExemptBoxes() {
    static const std::vector<std::array<float, 6>> none;
    static const std::vector<std::array<float, 6>> castleOfFire = {{560, 1180, 1760, 2250, 440, 470}};
    return engine->_currentLoadedMapId == MAP_MM8_CASTLE_OF_FIRE ? castleOfFire : none;
}

// `chf->areas` was just eroded by the full radius; `preErode` is the area map before it. Re-erode the pre-erosion map by the reduced
// radius and keep that result inside the exempt boxes only.
void erodeExemptBoxesLess(rcContext &ctx, const rcConfig &cfg, const std::vector<unsigned char> &preErode, rcCompactHeightfield &chf) {
    const std::vector<unsigned char> full(chf.areas, chf.areas + chf.spanCount);
    std::copy(preErode.begin(), preErode.end(), chf.areas);
    rcErodeWalkableArea(&ctx, std::min(kExemptRadiusCells, cfg.walkableRadius), chf);
    for (int cz = 0; cz < chf.height; ++cz) {
        for (int cx = 0; cx < chf.width; ++cx) {
            const float x = chf.bmin[0] + (cx + 0.5f) * cfg.cs, y = -(chf.bmin[2] + (cz + 0.5f) * cfg.cs);
            const rcCompactCell &c = chf.cells[cx + cz * chf.width];
            for (unsigned i = c.index, e = c.index + c.count; i < e; ++i) {
                const float z = chf.bmin[1] + chf.spans[i].y * cfg.ch;
                bool inside = false;
                for (const auto &b : erosionExemptBoxes()) inside = inside || (x >= b[0] && x <= b[2] && y >= b[1] && y <= b[3] && z >= b[4] && z <= b[5]);
                if (!inside) chf.areas[i] = full[i];
            }
        }
    }
}

// Builds every tile into `nav`; returns total polygon count.
int buildTiles(const Soup &s, const rcConfig &base, int tw, int th, float tileWorld, dtNavMesh *nav, const OffMesh &off,
               const Params &p) {
    Ctx ctx;
    int polys = 0;
    for (int ty = 0; ty < th; ty++) {
        for (int tx = 0; tx < tw; tx++) {
            rcConfig cfg = base;
            cfg.bmin[0] = s.bmin[0] + tx * tileWorld; cfg.bmin[1] = s.bmin[1]; cfg.bmin[2] = s.bmin[2] + ty * tileWorld;
            cfg.bmax[0] = cfg.bmin[0] + tileWorld; cfg.bmax[1] = s.bmax[1]; cfg.bmax[2] = cfg.bmin[2] + tileWorld;
            float tbmin[3], tbmax[3]; rcVcopy(tbmin, cfg.bmin); rcVcopy(tbmax, cfg.bmax);
            cfg.bmin[0] -= cfg.borderSize * cfg.cs; cfg.bmin[2] -= cfg.borderSize * cfg.cs;
            cfg.bmax[0] += cfg.borderSize * cfg.cs; cfg.bmax[2] += cfg.borderSize * cfg.cs;
            std::vector<int> tris; std::vector<unsigned char> areas, slopes;
            s.forTrisInRect(cfg.bmin[0], cfg.bmin[2], cfg.bmax[0], cfg.bmax[2], [&](int ti) {
                tris.push_back(s.t[ti * 3]); tris.push_back(s.t[ti * 3 + 1]); tris.push_back(s.t[ti * 3 + 2]);
                areas.push_back(s.area[ti]);
                slopes.push_back(s.terrainSlope[ti]);
            });
            if (tris.empty()) continue;
            int nt = static_cast<int>(tris.size() / 3), nv = static_cast<int>(s.v.size() / 3);
            rcHeightfield *hf = rcAllocHeightfield();
            if (!rcCreateHeightfield(&ctx, *hf, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch)) {
                rcFreeHeightField(hf);
                continue;
            }
            std::vector<unsigned char> triAreas(nt, 0);
            rcMarkWalkableTriangles(&ctx, cfg.walkableSlopeAngle, s.v.data(), nv, tris.data(), nt, triAreas.data());
            for (int i = 0; i < nt; i++)  // terrain is judged by the engine rule, see collectLevel
                if (slopes[i]) triAreas[i] = slopes[i] == 1 ? AREA_GROUND : RC_NULL_AREA;
            // a dry mesh leaves water unwalkable, so Recast's own radius erosion keeps routes (and the
            // party's body) off the shoreline instead of the walker finding the water by drowning.
            for (int i = 0; i < nt; i++) triAreas[i] = triAreas[i] && !(g_dryMesh && areas[i] == AREA_WATER) ? areas[i] : RC_NULL_AREA;
            rcRasterizeTriangles(&ctx, s.v.data(), nv, tris.data(), triAreas.data(), nt, *hf, cfg.walkableClimb);
            rcFilterLowHangingWalkableObstacles(&ctx, cfg.walkableClimb, *hf);
            if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) liftExactClearanceSpans(cfg, s.v.data(), tris, p.height, *hf);
            bool faithfulTile = std::any_of(slopes.begin(), slopes.end(), [](unsigned char k) { return k != 0; });
            if (uCurrentlyLoadedLevelType == LEVEL_INDOOR || !faithfulTile)
                rcFilterLedgeSpans(&ctx, cfg.walkableHeight, cfg.walkableClimb, *hf);
            else
                filterLedgeSpansKeepSlopes(cfg.walkableHeight, cfg.walkableClimb,
                                          std::max(cfg.walkableClimb, static_cast<int>(std::ceil(2 * cfg.cs * std::tan(p.slopeDeg * 3.14159265f / 180.0f) / cfg.ch))), *hf);
            rcFilterWalkableLowHeightSpans(&ctx, cfg.walkableHeight, *hf);
            rcCompactHeightfield *chf = rcAllocCompactHeightfield();
            bool ok = rcBuildCompactHeightfield(&ctx, cfg.walkableHeight, cfg.walkableClimb, *hf, *chf);
            rcFreeHeightField(hf);
            std::vector<unsigned char> preErodeAreas;
            if (ok && !erosionExemptBoxes().empty()) preErodeAreas.assign(chf->areas, chf->areas + chf->spanCount);
            ok = ok && rcErodeWalkableArea(&ctx, cfg.walkableRadius, *chf);
            if (ok && !preErodeAreas.empty()) erodeExemptBoxesLess(ctx, cfg, preErodeAreas, *chf);
            // A pressure plate (teleporter pad, trap, lift plate) is its own area: crossed only when there is no
            // reasonable way round - the party is never walked onto a plate by accident.
            for (const auto &tb : s.triggers)
                if (tb[3] >= cfg.bmin[0] && tb[0] <= cfg.bmax[0] && tb[5] >= cfg.bmin[2] && tb[2] <= cfg.bmax[2])
                    rcMarkBoxArea(&ctx, &tb[0], &tb[3], AREA_TRIGGER, *chf);
            ok = ok && rcBuildDistanceField(&ctx, *chf) &&
                 rcBuildRegions(&ctx, *chf, cfg.borderSize, cfg.minRegionArea, cfg.mergeRegionArea);
            rcContourSet *cset = rcAllocContourSet();
            ok = ok && rcBuildContours(&ctx, *chf, cfg.maxSimplificationError, cfg.maxEdgeLen, *cset);
            rcPolyMesh *pm = rcAllocPolyMesh();
            ok = ok && rcBuildPolyMesh(&ctx, *cset, cfg.maxVertsPerPoly, *pm);
            rcPolyMeshDetail *dm = rcAllocPolyMeshDetail();
            ok = ok && rcBuildPolyMeshDetail(&ctx, *pm, *chf, cfg.detailSampleDist, cfg.detailSampleMaxError, *dm);
            rcFreeCompactHeightfield(chf); rcFreeContourSet(cset);
            if (ok && pm->npolys > 0) {
                for (int i = 0; i < pm->npolys; i++) pm->flags[i] = pm->areas[i] == AREA_WATER ? (1 | kWaterFlag) : 1;
                dtNavMeshCreateParams cp{};
                cp.verts = pm->verts; cp.vertCount = pm->nverts; cp.polys = pm->polys; cp.polyAreas = pm->areas;
                cp.polyFlags = pm->flags; cp.polyCount = pm->npolys; cp.nvp = pm->nvp;
                cp.detailMeshes = dm->meshes; cp.detailVerts = dm->verts; cp.detailVertsCount = dm->nverts;
                cp.detailTris = dm->tris; cp.detailTriCount = dm->ntris;
                cp.offMeshConVerts = off.v.data(); cp.offMeshConRad = off.r.data(); cp.offMeshConDir = off.dir.data();
                cp.offMeshConAreas = off.area.data(); cp.offMeshConFlags = off.flags.data(); cp.offMeshConUserID = off.id.data();
                cp.offMeshConCount = off.count();
                cp.walkableHeight = p.height; cp.walkableRadius = p.radius; cp.walkableClimb = p.climb;
                cp.tileX = tx; cp.tileY = ty; cp.tileLayer = 0;
                rcVcopy(cp.bmin, pm->bmin); rcVcopy(cp.bmax, pm->bmax);
                cp.cs = cfg.cs; cp.ch = cfg.ch; cp.buildBvTree = true;
                unsigned char *data = nullptr; int size = 0;
                if (dtCreateNavMeshData(&cp, &data, &size)) {
                    if (dtStatusFailed(nav->addTile(data, size, DT_TILE_FREE_DATA, 0, nullptr)))
                        dtFree(data);
                    else
                        polys += pm->npolys;
                }
            }
            rcFreePolyMesh(pm); rcFreePolyMeshDetail(dm);
        }
    }
    return polys;
}

dtNavMesh *newNav(const Soup &s, int tw, int th, float tileWorld) {
    dtNavMeshParams np{};
    rcVcopy(np.orig, s.bmin);
    np.tileWidth = tileWorld; np.tileHeight = tileWorld;
    int tileBits = std::min(static_cast<int>(dtIlog2(dtNextPow2(static_cast<unsigned>(tw * th)))), 14);
    np.maxTiles = 1 << tileBits;
    np.maxPolys = 1 << (22 - tileBits);
    dtNavMesh *nav = dtAllocNavMesh();
    nav->init(&np);
    return nav;
}

// a climb over terrain the engine refuses to climb costs more than any way round it on a map 45000 units across,
// so the route takes one only when the mesh holds no other way.
constexpr float kSteepClimbCost = 1000.0f;

struct UphillFilter : dtQueryFilter {
    bool steepClimbsCost = false;

    float getCost(const float *pa, const float *pb, const dtPolyRef prevRef, const dtMeshTile *prevTile, const dtPoly *prevPoly,
                  const dtPolyRef curRef, const dtMeshTile *curTile, const dtPoly *curPoly, const dtPolyRef nextRef,
                  const dtMeshTile *nextTile, const dtPoly *nextPoly) const override {
        const float cost = dtQueryFilter::getCost(pa, pb, prevRef, prevTile, prevPoly, curRef, curTile, curPoly, nextRef, nextTile, nextPoly);
        // The engine refuses every step that ends higher on such a triangle, a step along its face as well, and the two ends of
        // a segment say only where it enters and leaves the polygon. A walk that drops by a body's height or more goes down it.
        const bool descends = pb[1] < pa[1] - 192.0f;  // Recast's y is up
        return steepClimbsCost && !descends && curPoly->getArea() == AREA_STEEP ? cost * kSteepClimbCost : cost;
    }
};

UphillFilter makeFilter() {
    UphillFilter f;
    f.steepClimbsCost = steepTerrainIsItsOwnArea();
    f.setIncludeFlags(0xffff); f.setExcludeFlags(0x2 | 0x4);  // 0x2 refused, 0x4 hurting drop (see findPath)
    f.setAreaCost(AREA_GROUND, 1.0f); f.setAreaCost(AREA_LAVA, 50.0f); f.setAreaCost(AREA_DROP, 1.5f);
    // walking through water drowns the party - a last resort (a goal only reachable by swimming), not a shortcut.
    f.setAreaCost(AREA_WATER, 40.0f);
    f.setAreaCost(AREA_TRIGGER, 40.0f); f.setAreaCost(AREA_DROP_HURT, 12.0f); f.setAreaCost(AREA_REFUSED, 60.0f);
    return f;
}

OffMesh makeDropLinks(const Soup &s, dtNavMesh *nav, const Params &p) {
    OffMesh off;
    if (p.maxDrop <= 0) return off;
    dtNavMeshQuery *q = dtAllocNavMeshQuery(); q->init(nav, 4096);
    UphillFilter f = makeFilter();
    // ponytail: up-jump links are Castle-of-Fire-scoped - indoor-wide they turned destroy-skeleton-transformer red (corpus); upgrade = prove a general rule per map
    const bool indoorLevel = engine->_currentLoadedMapId == MAP_MM8_CASTLE_OF_FIRE;
    const dtNavMesh *cnav = nav;
    for (int ti = 0; ti < cnav->getMaxTiles(); ti++) {
        const dtMeshTile *tile = cnav->getTile(ti);
        if (!tile || !tile->header) continue;
        for (int pi = 0; pi < tile->header->polyCount; pi++) {
            const dtPoly *poly = &tile->polys[pi];
            if (poly->getType() != DT_POLYTYPE_GROUND) continue;
            float cen[3] = {0, 0, 0};
            for (int j = 0; j < poly->vertCount; j++) rcVadd(cen, cen, &tile->verts[poly->verts[j] * 3]);
            dtVscale(cen, cen, 1.0f / poly->vertCount);
            for (int j = 0; j < poly->vertCount; j++) {
                if (poly->neis[j] != 0) continue;  // internal or tile-border edge
                const float *A = &tile->verts[poly->verts[j] * 3], *B = &tile->verts[poly->verts[(j + 1) % poly->vertCount] * 3];
                float ex = B[0] - A[0], ez = B[2] - A[2], el = std::sqrt(ex * ex + ez * ez);
                if (el < 1) continue;
                float nx = -ez / el, nz = ex / el, mx = (A[0] + B[0]) / 2, mz = (A[2] + B[2]) / 2;
                if ((cen[0] - mx) * nx + (cen[2] - mz) * nz > 0) {
                    nx = -nx;
                    nz = -nz;
                }
                int ns = static_cast<int>(el / 96.0f) + 1;
                for (int k = 0; k < ns; k++) {
                    float t = (k + 0.5f) / ns;
                    float P[3] = {A[0] + ex * t, A[1] + (B[1] - A[1]) * t, A[2] + ez * t};
                    dtPolyRef sref = 0; float sp[3], sext[3] = {8, 64, 8};
                    if (dtStatusFailed(q->findNearestPoly(P, sext, &f, &sref, sp)) || !sref) continue;
                    float off2 = p.radius * 2.0f + 16.0f;
                    float Q[3] = {sp[0] + nx * off2, sp[1], sp[2] + nz * off2};
                    float half = (p.maxDrop - p.climb) / 2;
                    float qc[3] = {Q[0], sp[1] - p.climb - half, Q[2]}, qe[3] = {p.radius, half, p.radius};
                    dtPolyRef polys[64]; int npoly = 0;
                    q->queryPolygons(qc, qe, &f, polys, &npoly, 64);
                    float bestH = -1e9f; bool have = false;
                    for (int m = 0; m < npoly; m++) {
                        float h;
                        if (dtStatusSucceed(q->getPolyHeight(polys[m], Q, &h)) && h < sp[1] - p.climb && h > sp[1] - p.maxDrop && h > bestH) {
                            bestH = h; have = true;
                        }
                    }
                    (void)bestH;  // prefilter removed: the engine probe below is the only judge
                    (void)have;
                    // The engine decides (edges confirmed by the engine's own movement tick): walk outward off
                    // this edge and see where the party ends up. Covers a fall and a slide alike.
                    Vec3f from = fromRc(sp), dir(nx, -nz, 0);  // Recast (x,z) outward -> world (x,-z)
                    bool landed = false, jumped = false; float L[3]; int fallDamage = 0; float linkReach = 400.0f;
                    // Short single steps first (a pit is taken by stopping over it, not by running across), then the
                    // long multi-hop walk that follows a slide down a slope.
                    static const float kReach[5] = {120.0f, 200.0f, 300.0f, 400.0f, 400.0f};
                    for (int attempt = 0; attempt < 10 && !landed; attempt++) {
                    int jumpMode = attempt % 2, reachIdx = attempt / 2;
                    bool multiHop = reachIdx == 4;
                    float reach = kReach[reachIdx];
                    Vec3f cur = from;
                    for (int hop = 0; hop < (multiHop ? 4 : 1) && !landed; hop++) {
                        EngineMoveProbe pr = engineProbeMove(cur, cur + dir * reach, reach, jumpMode == 1 && hop == 0, true);
                        fallDamage = std::max(fallDamage, pr.fallDamage);
                        if (pr.noFloor || pr.traveled < 8.0f) break;
                        cur = pr.position;
                        for (int settle = 0; pr.airborne && settle < 8; settle++) {  // a long fall outlasts one probe
                            pr = engineProbeMove(cur, cur, 0.0f, false, true);
                            if (pr.noFloor) break;
                            cur = pr.position;
                        }
                        if (pr.noFloor || pr.airborne) break;
                        float c[3]; toRc(cur, c);
                        float e2[3] = {p.radius, 48, p.radius};
                        dtPolyRef lr = 0; float lp[3];
                        q->findNearestPoly(c, e2, &f, &lr, lp);
                        // a jump also clears a riser a step cannot (Castle of Fire arrival room: a 64 u dais wall, the only way west).
                        bool jumpUp = indoorLevel && jumpMode == 1 && hop == 0 && lr && lp[1] > sp[1] + p.climb && lp[1] <= sp[1] + kMaxJumpUp;
                        if (jumpUp) {  // only where the upper side is NOT already walkably joined to this one (no shortcut over a connected route)
                            dtPolyRef joined[256]; int nj = 0;
                            dtStatus js = q->findPath(sref, lr, sp, lp, &f, joined, &nj, 256);
                            if (dtStatusSucceed(js) && !dtStatusDetail(js, DT_PARTIAL_RESULT) && nj > 0 && joined[nj - 1] == lr) jumpUp = false;
                        }
                        if (lr && (lp[1] < sp[1] - p.climb || jumpUp)) {
                            rcVcopy(L, lp);
                            landed = true;
                            jumped = jumpMode == 1;
                            linkReach = reach;
                        }
                        if (cur.z > from.z - 4.0f && hop > 0) break;  // not going down any more
                    }
                    }
                    if (!landed) continue;
                    {
                        // Verify the link exactly as the executor will take it: one straight walk from the edge to the
                        // landing (same jump). A probe that wandered down a slope to get there is not this link.
                        Vec3f land = fromRc(L);
                        float dist = planarDistance(from, land);
                        EngineMoveProbe v = engineProbeMove(from, land, std::max(dist, 1.0f), jumped, true);
                        int vDamage = v.fallDamage;
                        for (int settle = 0; v.airborne && settle < 8 && !v.noFloor; settle++) {
                            v = engineProbeMove(v.position, v.position, 0.0f, false, true);
                            vDamage = std::max(vDamage, v.fallDamage);
                        }
                        if (v.noFloor || v.airborne || planarDistance(v.position, land) > p.radius * 3 ||
                            std::fabs(v.position.z - land.z) > 64.0f)
                            continue;
                        fallDamage = vDamage;
                    }
                    off.v.insert(off.v.end(), sp, sp + 3); off.v.insert(off.v.end(), L, L + 3);
                    off.r.push_back(p.radius); off.dir.push_back(0);
                    off.area.push_back(fallDamage > 0 ? AREA_DROP_HURT : AREA_DROP);  // the engine's own fall-damage rule
                    off.flags.push_back(fallDamage > 0 ? 0x4 : 1); off.id.push_back(static_cast<unsigned>(off.r.size()));
                    off.jump.push_back(jumped ? 1 : 0);
                }
            }
        }
    }
    dtFreeNavMeshQuery(q);
    return off;
}

// The level id part of a mesh key ("100:ccoo...|params"): a refusal belongs to a level, not to one door state.
std::string levelOfKey(const std::string &key) { return key.substr(0, key.find_first_of("w:|")); }  // 'w' = dry mesh

struct Refusal { std::string level; Vec3f ahead; };
std::vector<Refusal> g_refusals;  // this walk's learned refusals; survive a rebuild, dropped by forgetRefusals()
bool applyRefusal(Built &b, const Vec3f &ahead);

// the built mesh is also kept on disk (MM8_NAVMESH_CACHE_DIR, unset = off), so a repeat game process on the same map
// loads it instead of rebuilding for ~30 s. The file name is a hash, the header repeats the full identity and is compared whole.
std::string g_cacheDirOverride;
bool g_cacheDirSet = false;

std::string cacheDir() {
    if (g_cacheDirSet) return g_cacheDirOverride;
    const char *e = std::getenv("MM8_NAVMESH_CACHE_DIR");
    return e ? e : "";
}

uint64_t fnv(const void *data, size_t n, uint64_t h = 1469598103934665603ull) {
    const unsigned char *p = static_cast<const unsigned char *>(data);
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

// Size and modification time of the running binary: a rebuilt binary never reuses a mesh.
std::string binaryIdentity() {
    static const std::string id = [] {
        std::error_code ec;
        std::filesystem::path exe;
#ifdef __APPLE__
        char buf[4096]; uint32_t len = sizeof(buf);
        if (_NSGetExecutablePath(buf, &len) == 0) exe = buf;
#else
        exe = std::filesystem::read_symlink("/proc/self/exe", ec);
#endif
        auto size = std::filesystem::file_size(exe, ec);
        if (ec) return std::string();
        auto mtime = std::filesystem::last_write_time(exe, ec);
        if (ec) return std::string();
        return fmt::format("{}:{}:{}", exe.filename().string(), size, mtime.time_since_epoch().count());
    }();
    return id;
}

uint64_t soupHash(const Soup &s) {
    uint64_t h = fnv(s.v.data(), s.v.size() * sizeof(float));
    h = fnv(s.t.data(), s.t.size() * sizeof(int), h);
    h = fnv(s.area.data(), s.area.size(), h);
    h = fnv(s.terrainSlope.data(), s.terrainSlope.size(), h);
    h = fnv(s.triggers.data(), s.triggers.size() * sizeof(s.triggers[0]), h);
    return h;
}

// The full identity of one mesh: what the build depends on. Empty = caching unavailable for this process.
std::string cacheIdentity(const std::string &key, const Soup &s) {
    const std::string bin = binaryIdentity();
    if (bin.empty()) return {};
    return fmt::format("MM8NAV1|{}|{}|{}|{}", key, bin, soupHash(s), s.t.size());
}

std::filesystem::path cacheFile(const std::string &dir, const std::string &identity) {
    return std::filesystem::path(dir) / fmt::format("{:016x}.navmesh", fnv(identity.data(), identity.size()));
}

template<class T> void put(std::string &out, const T &v) { out.append(reinterpret_cast<const char *>(&v), sizeof(T)); }
struct Reader {
    const std::string &d; size_t pos = 0; bool ok = true;
    template<class T> T get() {
        T v{};
        if (!ok || pos + sizeof(T) > d.size()) {
            ok = false; return v;
        }
        std::memcpy(&v, d.data() + pos, sizeof(T)); pos += sizeof(T);
        return v;
    }
    std::string bytes(size_t n) {
        if (!ok || n > d.size() - pos) {
            ok = false; return {};
        }
        std::string r = d.substr(pos, n); pos += n;
        return r;
    }
};

void saveToDisk(const std::string &dir, const std::string &identity, const Built &b) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    std::string out;
    put(out, static_cast<uint32_t>(identity.size())); out += identity;
    put(out, b.info.tiles); put(out, b.info.polys); put(out, b.info.dropLinks); put(out, b.info.tris);
    put(out, static_cast<uint32_t>(b.linkJump.size())); out.append(b.linkJump.data(), b.linkJump.size());
    put(out, *b.nav->getParams());
    uint32_t n = 0;
    for (int i = 0; i < b.nav->getMaxTiles(); i++) {
        const dtMeshTile *t = static_cast<const dtNavMesh *>(b.nav)->getTile(i);
        if (t && t->header && t->dataSize > 0)
            n++;
    }
    put(out, n);
    for (int i = 0; i < b.nav->getMaxTiles(); i++) {
        const dtMeshTile *t = static_cast<const dtNavMesh *>(b.nav)->getTile(i);
        if (!t || !t->header || t->dataSize <= 0) continue;
        put(out, b.nav->getTileRef(t));  // restored into the same slot: poly refs, and so query tie-breaks, match a fresh build
        put(out, static_cast<int32_t>(t->dataSize)); out.append(reinterpret_cast<const char *>(t->data), t->dataSize);
    }
    put(out, fnv(out.data(), out.size()));
    std::filesystem::path file = cacheFile(dir, identity), tmp = file;
    tmp += fmt::format(".tmp{}", static_cast<unsigned long long>(std::chrono::steady_clock::now().time_since_epoch().count()));
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f.write(out.data(), static_cast<std::streamsize>(out.size()));
        if (!f) {
            std::filesystem::remove(tmp, ec); return;
        }
    }
    std::filesystem::rename(tmp, file, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec); return;
    }
    // Bounded: keep the 64 newest meshes (a few MB each).
    std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> files;
    for (const auto &e : std::filesystem::directory_iterator(dir, ec))
        if (e.path().extension() == ".navmesh") files.push_back({e.last_write_time(ec), e.path()});
    if (files.size() > 64) {
        std::ranges::sort(files);
        for (size_t i = 0; i + 64 < files.size(); i++) std::filesystem::remove(files[i].second, ec);
    }
}

// Returns false on a miss, a mismatch or any damage (the caller rebuilds). Fills `b` only on success.
bool loadFromDisk(const std::string &dir, const std::string &identity, Built &b) {
    std::ifstream f(cacheFile(dir, identity), std::ios::binary);
    if (!f) return false;
    std::string d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < sizeof(uint64_t)) return false;
    uint64_t sum; std::memcpy(&sum, d.data() + d.size() - sizeof(sum), sizeof(sum));
    if (fnv(d.data(), d.size() - sizeof(sum)) != sum) return false;
    d.resize(d.size() - sizeof(sum));
    Reader r{d};
    uint32_t idLen = r.get<uint32_t>();
    if (r.bytes(idLen) != identity) return false;
    BuildInfo info;
    info.tiles = r.get<int>(); info.polys = r.get<int>(); info.dropLinks = r.get<int>(); info.tris = r.get<int>();
    uint32_t jumps = r.get<uint32_t>();
    std::string jb = r.bytes(jumps);
    dtNavMeshParams np = r.get<dtNavMeshParams>();
    uint32_t n = r.get<uint32_t>();
    if (!r.ok) return false;
    dtNavMesh *nav = dtAllocNavMesh();
    if (!nav || dtStatusFailed(nav->init(&np))) {
        dtFreeNavMesh(nav); return false;
    }
    bool ok = true;
    for (uint32_t i = 0; i < n && ok; i++) {
        dtTileRef ref = r.get<dtTileRef>();
        int32_t size = r.get<int32_t>();
        if (!r.ok || size <= 0) {
            ok = false; break;
        }
        std::string tile = r.bytes(static_cast<size_t>(size));
        if (!r.ok) {
            ok = false; break;
        }
        unsigned char *data = static_cast<unsigned char *>(dtAlloc(static_cast<size_t>(size), DT_ALLOC_PERM));
        if (!data) {
            ok = false; break;
        }
        std::memcpy(data, tile.data(), static_cast<size_t>(size));
        if (dtStatusFailed(nav->addTile(data, size, DT_TILE_FREE_DATA, ref, nullptr))) {
            dtFree(data); ok = false;
        }
    }
    if (!ok || r.pos != d.size()) {
        dtFreeNavMesh(nav); return false;
    }
    b.linkJump.assign(jb.begin(), jb.end());
    b.nav = nav;
    b.query = dtAllocNavMeshQuery();
    b.query->init(nav, 65535);
    info.key = b.key;
    b.info = info;
    return true;
}

BuildInfo ensureBuilt() {
    std::string key = currentKey();
    if (g_built && g_built->key == key) return g_built->info;
    auto t0 = std::chrono::steady_clock::now();
    auto b = std::make_unique<Built>();
    b->key = key;
    std::string what;
    b->soup = collectLevel(&what);
    const Soup &s = b->soup;
    const std::string dir = cacheDir();
    const std::string identity = dir.empty() ? std::string() : cacheIdentity(key, s);
    if (!identity.empty() && loadFromDisk(dir, identity, *b)) {
        b->info.fromCache = true;
        b->info.buildMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        MM_INFO("[NavMesh] CACHE hit {} key={} tris={} tiles={} polys={} dropLinks={} loadMs={:.0f}", what, key, b->info.tris, b->info.tiles,
                b->info.polys, b->info.dropLinks, b->info.buildMs);
        std::erase_if(g_refusals, [&](const Refusal &r) { return r.level != levelOfKey(key); });
        for (const Refusal &r : g_refusals) applyRefusal(*b, r.ahead);
        g_built = std::move(b);
        return g_built->info;
    }
    if (!identity.empty()) MM_INFO("[NavMesh] CACHE miss {} key={}", what, key);
    const Params &p = kParams;
    bool indoor = uCurrentlyLoadedLevelType == LEVEL_INDOOR;
    rcConfig cfg{};
    cfg.cs = indoor ? p.cs : p.csOutdoor; cfg.ch = p.ch;
    cfg.walkableSlopeAngle = p.slopeDeg;
    cfg.walkableHeight = static_cast<int>(std::ceil(p.height / cfg.ch));
    cfg.walkableClimb = static_cast<int>(std::floor(p.climb / cfg.ch));
    cfg.walkableRadius = static_cast<int>(std::ceil(p.radius / cfg.cs));
    // Plane of Fire's route is a 1-cell (512 u) causeway with cliffs either side; the funnel path hugs its eroded edge
    // (72 u from the real one) and 20 flying Fire Elementals shoving the party sideways push it over (measured: x drifts -451 -> -519,
    // the cliff slope blocks it, then the party is off the mesh: no-route). Scoped to this map: two more cells of margin.
    // ponytail: map-scoped like faithfulTerrainAt; the general form is a path offset away from boundary edges.
    if (engine->_currentLoadedMapId == MAP_MM8_PLANE_OF_FIRE) cfg.walkableRadius += 2;
    cfg.maxEdgeLen = static_cast<int>(384 / cfg.cs);
    cfg.maxSimplificationError = 1.3f;
    cfg.minRegionArea = 2 * 2;  cfg.mergeRegionArea = 20 * 20; cfg.maxVertsPerPoly = 6;  // small min: a pressure-plate area must never be pruned into a hole
    cfg.detailSampleDist = cfg.cs * 6; cfg.detailSampleMaxError = cfg.ch;
    cfg.tileSize = 64; cfg.borderSize = cfg.walkableRadius + 3;
    cfg.width = cfg.tileSize + cfg.borderSize * 2; cfg.height = cfg.width;
    float tileWorld = cfg.tileSize * cfg.cs;
    int tw = static_cast<int>((s.bmax[0] - s.bmin[0]) / tileWorld) + 1, th = static_cast<int>((s.bmax[2] - s.bmin[2]) / tileWorld) + 1;
    OffMesh none;
    dtNavMesh *nav = newNav(s, tw, th, tileWorld);
    int polys = buildTiles(s, cfg, tw, th, tileWorld, nav, none, p);
    OffMesh drops = makeDropLinks(s, nav, p);
    if (drops.count() > 0) {
        dtFreeNavMesh(nav);
        nav = newNav(s, tw, th, tileWorld);
        polys = buildTiles(s, cfg, tw, th, tileWorld, nav, drops, p);
    }
    b->linkJump = drops.jump;
    b->nav = nav;
    b->query = dtAllocNavMeshQuery();
    b->query->init(nav, 65535);
    b->info.key = key; b->info.tiles = tw * th; b->info.polys = polys; b->info.dropLinks = drops.count();
    b->info.tris = static_cast<int>(s.t.size() / 3);
    b->info.buildMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    MM_INFO("[NavMesh] BUILD {} key={} tris={} tiles={} polys={} dropLinks={} ms={:.0f} bbox=({:.0f},{:.0f},{:.0f})-({:.0f},{:.0f},{:.0f})", what, key, b->info.tris,
                 b->info.tiles, polys, b->info.dropLinks, b->info.buildMs, s.bmin[0], s.bmin[1], s.bmin[2], s.bmax[0], s.bmax[1], s.bmax[2]);
    if (!identity.empty()) saveToDisk(dir, identity, *b);
    // A rebuild (a door changed state) re-applies this walk's refusals to the fresh polygons.
    std::erase_if(g_refusals, [&](const Refusal &r) { return r.level != levelOfKey(key); });  // another level's memory is stale
    for (const Refusal &r : g_refusals) applyRefusal(*b, r.ahead);
    g_built = std::move(b);
    return g_built->info;
}

// Level-aware snap: the polygon under the party's feet, not merely the nearest one in 3D. Prefers a polygon whose
// surface is within a step of `z` (below first), then anything below within `below`, then the nearest overall.
dtPolyRef snapLevel(dtNavMeshQuery *q, const dtQueryFilter &f, const float *c, float horiz, float below, float climb, float *out) {
    float ext[3] = {horiz, below, horiz};
    dtPolyRef polys[256]; int n = 0;
    q->queryPolygons(c, ext, &f, polys, &n, 256);
    dtPolyRef best = 0; float bestScore = 1e30f; float bp[3];
    for (int i = 0; i < n; i++) {
        float cp[3]; bool over = false;
        if (dtStatusFailed(q->closestPointOnPoly(polys[i], c, cp, &over))) continue;
        float dy = cp[1] - c[1];               // + above the feet, - below
        float dh = std::sqrt((cp[0] - c[0]) * (cp[0] - c[0]) + (cp[2] - c[2]) * (cp[2] - c[2]));
        float score;
        if (dy <= climb && dy >= -climb) score = dh;                    // same level
        else if (dy < -climb) score = 10000.0f + dh - dy * 0.5f;         // below: fall back to it
        else score = 100000.0f + dh + dy;                               // above: last resort
        if (score < bestScore) {
            bestScore = score;
            best = polys[i];
            rcVcopy(bp, cp);
        }
    }
    if (best) rcVcopy(out, bp);
    return best;
}

// does the floor under the straight leg a->b RISE across a face steeper than the mesh's own slope gate? Such a face
// is in the mesh only because walkableClimb bridged it as a step, and the engine slides the party back off it (its gate
// is 0 < normal.z < 0.70767, Collisions.cpp). A face AT 45 degrees (normal.z 0.70711, e.g. Castle of Fire face 23) is
// inside the mesh's gate and the walker climbs it, so it is left alone. So are the engine's per-face exemptions and its
// invisible in-between catch-all. A descent across such a face is fine: the party slides down it.
bool legClimbsSteepIndoorFace(const Vec3f &a, const Vec3f &b) {
    constexpr float kStep = 16.0f, kMinRise = 16.0f;
    const float meshSlopeGateZ = std::cos(kParams.slopeDeg * 3.14159265f / 180.0f) - 0.001f;
    int n = std::max(1, static_cast<int>(planarDistance(a, b) / kStep));
    float prevZ = 0, steepRise = 0;
    bool havePrev = false, prevSteep = false;
    for (int k = 0; k <= n; k++) {
        Vec3f q = a + (b - a) * (static_cast<float>(k) / n);
        q.z += 40;  // above a floor the leg's own z sits a little under
        int faceId = -1;
        float z = BLV_GetFloorLevel(q, pIndoor->GetSector(q), &faceId);
        if (faceId < 0 || z <= -30000) continue;
        const BLVFace &f = pIndoor->faces[faceId];
        bool steep = f.facePlane.normal.z > 0.0f && f.facePlane.normal.z < meshSlopeGateZ &&
                     !IsIndoorFaceSlopeExempt(engine->_currentLoadedMapId, faceId, f) &&
                     !(f.Invisible() && f.polygonType == POLYGON_InBetweenFloorAndWall);
        if (havePrev && (steep || prevSteep) && z > prevZ) steepRise += z - prevZ;  // onto, up, or off the top of the face
        prevZ = z;
        havePrev = true;
        prevSteep = steep;
    }
    return steepRise >= kMinRise;
}

// closes the polygons a hazard disc covers for the lifetime of one path query. A polygon is covered when its centre
// lies inside a disc. The polygons `keepA` and `keepB` (the route's own start and goal) stay open. The flags go back on
// destruction, so the mesh the next query sees is the same one.
class HazardClosure {
 public:
    HazardClosure(dtNavMesh &nav, const std::vector<HazardDisc> &discs, dtPolyRef keepA, dtPolyRef keepB) : nav_(nav) {
        for (const HazardDisc &d : discs)
            closeDisc(d, keepA, keepB);
    }
    ~HazardClosure() {
        for (const auto &[ref, flags] : saved_)
            nav_.setPolyFlags(ref, flags);
    }
    HazardClosure(const HazardClosure &) = delete;
    HazardClosure &operator=(const HazardClosure &) = delete;

 private:
    void closeDisc(const HazardDisc &d, dtPolyRef keepA, dtPolyRef keepB) {
        float c[3];
        toRc(d.center, c);
        const float r = d.radius;
        const dtNavMesh &cnav = nav_;
        for (int ti = 0; ti < cnav.getMaxTiles(); ti++) {
            const dtMeshTile *tile = cnav.getTile(ti);
            if (!tile || !tile->header)
                continue;
            const dtMeshHeader *h = tile->header;
            if (h->bmax[0] < c[0] - r || h->bmin[0] > c[0] + r || h->bmax[1] < c[1] - r || h->bmin[1] > c[1] + r ||
                h->bmax[2] < c[2] - r || h->bmin[2] > c[2] + r)
                continue;
            for (int pi = 0; pi < h->polyCount; pi++) {
                const dtPoly *poly = &tile->polys[pi];
                dtPolyRef ref = cnav.getPolyRefBase(tile) | static_cast<dtPolyRef>(pi);
                if ((poly->flags & kHazardFlag) || ref == keepA || ref == keepB || !centreWithin(tile, poly, d))
                    continue;
                saved_.push_back({ref, poly->flags});
                nav_.setPolyFlags(ref, poly->flags | kHazardFlag);
            }
        }
    }

    static bool centreWithin(const dtMeshTile *tile, const dtPoly *poly, const HazardDisc &d) {
        float c[3] = {0, 0, 0};
        for (int i = 0; i < poly->vertCount; i++)
            for (int k = 0; k < 3; k++)
                c[k] += tile->verts[poly->verts[i] * 3 + k] / poly->vertCount;
        Vec3f off = fromRc(c) - d.center;
        return off.x * off.x + off.y * off.y + off.z * off.z <= d.radius * d.radius;
    }

    dtNavMesh &nav_;
    std::vector<std::pair<dtPolyRef, unsigned short>> saved_;  // poly and its flags before this closure
};

Path findPathWith(const Vec3f &from, const Vec3f &to, bool allowHurt, bool dryOnly, const std::vector<HazardDisc> &hazards) {
    Path r;
    ensureBuilt();
    auto t0 = std::chrono::steady_clock::now();
    dtNavMeshQuery *q = g_built->query;
    UphillFilter f = makeFilter();
    if (allowHurt) f.setExcludeFlags(0x2);
    if (dryOnly) f.setExcludeFlags(f.getExcludeFlags() | kWaterFlag);
    UphillFilter pathFilter = f;
    pathFilter.setExcludeFlags(f.getExcludeFlags() | kHazardFlag);
    const Params &p = kParams;
    float s[3], e[3]; toRc(from, s); toRc(to, e);
    dtPolyRef sr = 0, er = 0; float sp[3], ep[3];
    sr = snapLevel(q, f, s, p.radius * 3, 256, p.climb, sp);
    bool atFeet = sr && std::fabs(sp[1] - s[1]) <= p.climb && std::hypot(sp[0] - s[0], sp[2] - s[2]) <= 40.0f;
    // (PM tick 7): the engine-probed candidate search, shared by two callers below - a
    // party found genuinely off the mesh, and (new) a party ON the mesh but snapped onto a
    // polygon the main graph never reaches at all (a disconnected "island", e.g. a foundation lip
    // Recast's own tiling left as its own connected component - confirmed live, this ticket:
    // `findPath` returns `np==1`, `path[0]==sr`, a real `DT_PARTIAL_RESULT` that never leaves the
    // start polygon). Only a candidate the ENGINE actually walks the party onto counts - never a
    // bare navmesh point - so this never picks a polygon the party cannot really stand on either.
    auto recoverStart = [&](dtPolyRef excludeRef, dtPolyRef *outRef, float *outPos) -> bool {
        float ext2[3] = {768, 512, 768};
        dtPolyRef cand[128]; int nc = 0;
        q->queryPolygons(s, ext2, &f, cand, &nc, 128);
        std::vector<std::pair<float, std::array<float, 3>>> pts;
        std::vector<dtPolyRef> refs;
        for (int i = 0; i < nc; i++) {
            if (cand[i] == excludeRef) continue;
            float cp[3]; bool over = false;
            if (dtStatusFailed(q->closestPointOnPoly(cand[i], s, cp, &over))) continue;
            float dh = std::hypot(cp[0] - s[0], cp[2] - s[2]), dy = std::fabs(cp[1] - s[1]);
            pts.push_back({dh + dy * 2.0f, {cp[0], cp[1], cp[2]}});
            refs.push_back(cand[i]);
        }
        std::vector<size_t> order(pts.size());
        for (size_t i = 0; i < order.size(); i++) order[i] = i;
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return pts[a].first < pts[b].first; });
        int tried = 0;
        for (size_t oi : order) {
            if (tried++ >= 12) break;
            Vec3f target = fromRc(pts[oi].second.data());
            float dist = std::max(planarDistance(from, target), 1.0f);
            EngineMoveProbe pr = engineProbeMove(from, target, dist, false, true);
            if (!pr.noFloor && planarDistance(pr.position, target) <= 48.0f && std::fabs(pr.position.z - target.z) <= 96.0f) {
                *outRef = refs[oi];
                rcVcopy(outPos, pts[oi].second.data());
                return true;
            }
        }
        if (excludeRef) {
            // the probe above walks whole ticks and OVERSHOOTS a nearby target (measured: target (768,-912)
            // -> probe ends (923,-902)), so a candidate close to the party can never land within 48 units of it and
            // every one of them "failed" - the party at the end of a partial route then had no way off its island
            // polygon (`allFailed=true`, `go-to 'Thanys' House' -> no-route moved=0`). Island retry only, after
            // the exact pass above found nothing: a clear straight walk that reaches the target's distance and
            // lands at the target's height counts, wherever along the line the last tick ended.
            tried = 0;
            for (size_t oi : order) {
                if (tried++ >= 40) break;
                Vec3f target = fromRc(pts[oi].second.data());
                float dist = std::max(planarDistance(from, target), 1.0f);
                EngineMoveProbe pr = engineProbeMove(from, target, dist, false, true);
                if (pr.noFloor || std::fabs(pr.position.z - target.z) > 96.0f) continue;
                float dx = target.x - from.x, dy = target.y - from.y;
                float px = pr.position.x - from.x, py = pr.position.y - from.y;
                float along = (px * dx + py * dy) / dist, across = std::fabs(px * dy - py * dx) / dist;
                if (along >= dist - 48.0f && across <= 48.0f) {
                    *outRef = refs[oi];
                    rcVcopy(outPos, pts[oi].second.data());
                    return true;
                }
            }
        }
        if (excludeRef)  // (PM tick 7): island-retry diagnostics only - never on the hot path.
            MM_INFO("[NavRes-ISLAND-RETRY] exclude={} candidatesFound={} candidatesAfterExclude={} triedEngineProbe={} allFailed=true",
                         excludeRef, nc, pts.size(), std::min<size_t>(pts.size(), 12));
        return false;
    };
    if (!atFeet) {
        // Standing off the mesh (a ledge lip, a slope, a spot the erosion trimmed): the way back onto it is the
        // nearest mesh point the ENGINE actually walks the party to from here - not merely the nearest in 3D.
        dtPolyRef newRef = 0; float newPos[3];
        if (recoverStart(0, &newRef, newPos)) {
            sr = newRef; rcVcopy(sp, newPos);
        } else {
            sr = snapLevel(q, f, s, 768, 512, p.climb, sp);
        }
    }
    er = snapLevel(q, f, e, p.radius * 3, 256, p.climb, ep);
    // a polygon more than a step above/below the goal is another floor (a ledge, a hill top, a chest above
    // the floor), not the goal's own ground: the goal is off the mesh (the snap stays only as the place to head
    // for; the walker finishes with an engine-probed approach).
    constexpr float kGoalSameFloorDy = 128.0f;  // a chest/NPC point sits a hand above its own floor; 250+ is another floor
    bool goalOnOwnFloor = er != 0 && std::fabs(ep[1] - e[1]) <= kGoalSameFloorDy;
    r.startOnMesh = sr != 0; r.goalOnMesh = goalOnOwnFloor;
    if (sr) r.startSnap = fromRc(sp);
    if (er) r.goalSnap = fromRc(ep);
    if (!sr) {  // nothing near the goal: still try to head for the closest reachable point toward it
        r.queryMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return r;
    }
    // Goal off the mesh (a face centroid in a wall, a map-edge point carrying the party's own height): widen,
    // mostly vertically - any ground near that spot in plan view will do for such a goal.
    // the ground the engine would put the party on near the goal (same level) before any far floor.
    if (!er) er = snapLevel(q, f, e, 512, 512, p.climb, ep);
    if (!er) er = snapLevel(q, f, e, 512, 4096, p.climb, ep);
    if (!er) er = snapLevel(q, f, e, 1536, 8192, p.climb, ep);
    if (!er) {
        {
            r.queryMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
    }
    // (PM tick 7): the actual `findPath` -> `findStraightPath` -> points-building pass,
    // wrapped so it can be re-run against a RECOVERED start polygon below (an island retry) without
    // duplicating this logic. Populates `r`'s route fields from the CURRENT `sr`/`sp`; returns the
    // raw `findPath` status/poly-count pair for the island-vs-something-else instrumentation.
    dtStatus lastFindPathStatus = 0;
    int lastNp = 0, lastNs = 0;
    dtPolyRef lastPathTail = 0;
    static dtPolyRef path[8192];
    static float straight[8192 * 3];
    static unsigned char sflags[8192];
    static dtPolyRef srefs[8192];
    auto computeFromStart = [&]() {
        int np = 0;
        dtStatus st;
        {
            HazardClosure closed(*g_built->nav, hazards, sr, er);
            st = q->findPath(sr, er, sp, ep, &pathFilter, path, &np, 8192);
        }
        r.found = dtStatusSucceed(st) && np > 0 && path[np - 1] == er && !(st & DT_PARTIAL_RESULT);
        r.steepClimbs = 0;
        auto polyHeight = [&](dtPolyRef ref) {
            const dtMeshTile *tile = nullptr;
            const dtPoly *poly = nullptr;
            g_built->nav->getTileAndPolyByRefUnsafe(ref, &tile, &poly);
            float sum = 0;
            for (int v = 0; v < poly->vertCount; v++)
                sum += tile->verts[poly->verts[v] * 3 + 1];
            return std::pair(sum / poly->vertCount, poly->getArea());
        };
        for (int i = 1; i + 1 < np; i++)
            if (polyHeight(path[i]).second == AREA_STEEP && polyHeight(path[i + 1]).first >= polyHeight(path[i - 1]).first - 192.0f)
                r.steepClimbs++;
        int ns = 0;
        float endp[3]; rcVcopy(endp, ep);
        if (!r.found && np > 0) {  // partial: aim at the closest point of the last polygon
            q->closestPointOnPoly(path[np - 1], ep, endp, nullptr);
        }
        q->findStraightPath(sp, endp, path, np, straight, sflags, srefs, &ns, 8192);
        Vec3f prev = from;
        // A mesh point straight above/below the party is not somewhere it can walk to (its floor is simply not in the
        // mesh, e.g. d17's arrival ledge, ): only a point off to the side is a real way back.
        if (planarDistance(from, fromRc(sp)) > 40.0f) {
            r.firstIsApproach = true;
            r.points.push_back(fromRc(sp));  // first get back onto the mesh
            // ...unless that mesh point is a floor far below the party (a ledge over a lower layer, Ogre Fortress
            // (-4313,-147,-354) -> snap (-4584,-136,-888)): the approach IS the descent, so hand it over as the drop it is -
            // a plain edge made the walker refuse it ("not walking off the ledge") forever.
            constexpr float kLedgeDropDy = 128.0f;
            r.legIsDrop.push_back(from.z - fromRc(sp).z > kLedgeDropDy);
            r.legIsJump.push_back(false);
            r.length += (fromRc(sp) - prev).length();
            prev = fromRc(sp);
        }
        for (int i = 1; i < ns; i++) {
            Vec3f pt = fromRc(&straight[i * 3]);
            r.points.push_back(pt);
            bool viaLink = (sflags[i - 1] & DT_STRAIGHTPATH_OFFMESH_CONNECTION) != 0;
            r.legIsDrop.push_back(viaLink);
            bool jump = false;
            if (viaLink) {
                const dtOffMeshConnection *con = g_built->nav->getOffMeshConnectionByRef(srefs[i - 1]);
                if (con && con->userId >= 1 && con->userId <= g_built->linkJump.size()) jump = g_built->linkJump[con->userId - 1];
            }
            r.legIsJump.push_back(jump);
            r.length += (pt - prev).length();
            prev = pt;
        }
        lastFindPathStatus = st; lastNp = np; lastNs = ns; lastPathTail = np > 0 ? path[np - 1] : 0;
    };
    computeFromStart();
    if (r.points.empty()) {
        // (PM tick 7): the "island" recovery - `sr` is a real, engine-walkable polygon
        // (`atFeet` true, or the off-mesh recovery above already engine-probed it), but `findPath`
        // never leaves it at all (confirmed live, this ticket: `np==1`, `path[0]==sr`, a
        // `DT_PARTIAL_RESULT` status - Recast's own tiling left this polygon its own disconnected
        // component, e.g. a foundation lip, with no portal edge into the main graph at all). Retry
        // ONCE from a different, still engine-walkable candidate near the party, excluding the
        // island polygon - the SAME engine-probed search the off-mesh case above already trusts.
        dtPolyRef newRef = 0; float newPos[3];
        if (recoverStart(sr, &newRef, newPos)) {
            sr = newRef; rcVcopy(sp, newPos);
            r.startSnap = fromRc(sp);
            r.firstIsApproach = false;
            r.points.clear(); r.legIsDrop.clear(); r.legIsJump.clear(); r.length = 0; r.found = false;
            computeFromStart();
        }
    }
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        // `faceOnly`: only the faces' box meets the segment, the rim-vertex box (what every route was checked against before
        // ) does not. Those doors are new to the walker; it treats them only when the party stands at the slab.
        struct DoorHit { float along; uint32_t doorId; Vec3f at; bool faceOnly; };
        std::vector<DoorHit> hits;
        float along = 0;
        Vec3f a = from;
        const float pad = p.radius;
        auto inBox = [&](const DoorBox &bb, const Vec3f &q) {
            return q.x >= bb.x1 - pad && q.x <= bb.x2 + pad && q.y >= bb.y1 - pad && q.y <= bb.y2 + pad &&
                   q.z + p.height >= bb.z1 && q.z <= bb.z2 + pad;
        };
        for (const Vec3f &b : r.points) {
            for (const BLVDoor &d : pIndoor->doors) {
                if (d.numVertices == 0 || d.state == DOOR_OPEN || d.state == DOOR_OPENING || !doorBumpOpenable(d)) continue;
                const DoorBox rim = doorBox(d, false), whole = doorBox(d);
                // segment vs padded box, sampled (legs are short; exactness is not needed to name the door)
                int n = std::max(2, static_cast<int>((b - a).length() / 24.0f));
                bool rimHit = false, wholeHit = false;
                Vec3f wholeAt{};
                float wholeAlong = 0;
                for (int k = 0; k <= n && !rimHit; k++) {
                    Vec3f q = a + (b - a) * (static_cast<float>(k) / n);
                    if (inBox(rim, q)) {
                        rimHit = true;
                        hits.push_back({along + (q - a).length(), d.doorId, q, false});
                    } else if (!wholeHit && inBox(whole, q)) {
                        wholeHit = true;
                        wholeAt = q;
                        wholeAlong = along + (q - a).length();
                    }
                }
                // A car the party rides (m17's doors 71/72) is not a wall to open: pressing its plate at plan time moves the car early.
                // ponytail: not in the Castles of Fire and Air. m17-elemental-hearts (its chain) passes there on timings a plan-time press shifts
                // by a few ticks (Castle of Air door 1 pressed at plan time, 195 vs 197 u, then a live elemental in the ev72 view ray, the Earth lift's opener at 536
                // u instead of 509); re-proving that card is its own ticket. Upgrade = lift this once that card is re-proven.
                if (!rimHit && wholeHit && !doorHasDeck(d) && engine->_currentLoadedMapId != MAP_MM8_CASTLE_OF_FIRE &&
                    engine->_currentLoadedMapId != MAP_MM8_CASTLE_OF_AIR) hits.push_back({wholeAlong, d.doorId, wholeAt, true});
            }
            along += (b - a).length();
            a = b;
        }
        std::sort(hits.begin(), hits.end(), [](const DoorHit &l, const DoorHit &h) { return l.along != h.along ? l.along < h.along : l.doorId < h.doorId; });
        for (const DoorHit &h : hits) {
            if (std::find(r.doorsOnPath.begin(), r.doorsOnPath.end(), h.doorId) != r.doorsOnPath.end()) continue;
            const bool hasRimHit = std::ranges::any_of(hits, [&](const DoorHit &o) { return o.doorId == h.doorId && !o.faceOnly; });
            if (h.faceOnly && hasRimHit)
                continue;
            r.doorsOnPath.push_back(h.doorId);
            r.doorCrossings.push_back(h.at);
            r.doorFaceOnly.push_back(h.faceOnly);
        }
        // a walk leg that climbs a face steeper than the mesh's slope gate can't be walked. Recast's walkableClimb
        // bridges a short steep riser, but the engine slides back off it. Plane of Earth face 260 (normal.z 0.44, up to
        // 96 u) is the only way back up from the lift: the walker slid at (-1699,2173,-536) forever, and the retail X-key
        // jump climbs it. Such a leg is handed over exactly like a jump link (drop + jump): the walker holds X through it, and
        // its ledge guard lets the airborne burst run once the dry run lands it survivably (a jump-only flag was trimmed to
        // the frames before take-off: "would still be falling - walking 4 of 8").
        Vec3f legFrom = from;
        for (size_t i = 0; i < r.points.size(); i++) {
            if (!r.legIsDrop[i] && !r.legIsJump[i] && legClimbsSteepIndoorFace(legFrom, r.points[i])) {
                r.legIsDrop[i] = true;
                r.legIsJump[i] = true;
                // The corner Detour puts at the riser's foot is ~17 u from it, inside the party radius (37). Take off one radius back
                // when that is plain floor. Measured: without this, the jump leg's dry run never landed (from the NW corner
                // (-1771,2248): "walking 0 of 8", stuck); with it, the leg lands on face 3276.
                if (i > 0) {
                    Vec3f dir = r.points[i] - r.points[i - 1];
                    dir.z = 0;
                    dir.normalize();
                    Vec3f back = r.points[i - 1] - dir * p.radius;
                    if (!legClimbsSteepIndoorFace(back, r.points[i - 1]) && std::abs(floorUnderPoint(back) - r.points[i - 1].z) < 24.0f)
                        r.points[i - 1] = back;
                }
            }
            legFrom = r.points[i];
        }
    }
    if (r.found && r.points.empty()) {  // already there (same polygon, goal within a step)
        r.points.push_back(fromRc(ep));
        r.legIsDrop.push_back(false);
        r.legIsJump.push_back(false);
    }
    // (PM tick 7): island-vs-something-else instrumentation for the corpus regression -
    // only logged on the rare, already-interesting case (the route STILL came back with no points
    // at all, even after the island retry above). `np==1 && path[0]==sr` is the island signature;
    // anything else (partial progress that still didn't reach `er`) is a different gap.
    if (r.points.empty()) {
        MM_INFO("[NavRes-EMPTY] from=({:.0f},{:.0f},{:.0f}) to=({:.0f},{:.0f},{:.0f}) sr={} atFeet={} "
                     "startSnap=({:.1f},{:.1f},{:.1f}) er={} findPathStatus={:#x} np={} ns={} "
                     "lastPathPoly={} pathReachesGoalPoly={}",
                     from.x, from.y, from.z, to.x, to.y, to.z, sr, atFeet, sp[0], sp[1], sp[2], er,
                     static_cast<unsigned>(lastFindPathStatus), lastNp, lastNs, lastPathTail, lastPathTail == er);
    }
    r.queryMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return r;
}

// Marks the polygon nearest `ahead` refused on `b`. False when there is none, or it is already refused.
bool applyRefusal(Built &b, const Vec3f &ahead) {
    float c[3]; toRc(ahead, c);
    float ext[3] = {16, 64, 16};
    dtPolyRef ref = 0; float sp[3];
    UphillFilter f = makeFilter();
    b.query->findNearestPoly(c, ext, &f, &ref, sp);
    if (!ref) {
        // (req 4): a refused DROP/JUMP link leaves nothing to find ahead (the takeoff edge ends in the void), so
        // the refusal used to be dropped and the search took the same link again. Refuse the off-mesh connection whose
        // takeoff is nearest instead.
        const dtNavMesh *cnav = b.nav;
        float bestD = kParams.radius * 5.0f;
        for (int ti = 0; ti < cnav->getMaxTiles(); ti++) {
            const dtMeshTile *tile = cnav->getTile(ti);
            if (!tile || !tile->header) continue;
            for (int pi = 0; pi < tile->header->polyCount; pi++) {
                const dtPoly *poly = &tile->polys[pi];
                if (poly->getType() != DT_POLYTYPE_OFFMESH_CONNECTION) continue;
                const float *A = &tile->verts[poly->verts[0] * 3];
                float d = std::hypot(A[0] - c[0], A[2] - c[2]);
                if (d < bestD && std::fabs(A[1] - c[1]) < 96.0f) {
                    bestD = d;
                    ref = cnav->getPolyRefBase(tile) | static_cast<dtPolyRef>(pi);
                }
            }
        }
        if (!ref) return false;
    }
    // A refusal is a preference, never a wall (the old sector router's own rule): the polygon gets
    // expensive, not forbidden - when it is the only way through, the path still takes it.
    unsigned char area = 0;
    b.nav->getPolyArea(ref, &area);
    if (area == AREA_REFUSED) return false;
    b.nav->setPolyArea(ref, AREA_REFUSED);
    b.refused.push_back({ref, area});
    return true;
}

}  // namespace

void invalidate() { g_built.reset(); }
BuildInfo lastBuildInfo() { return g_built ? g_built->info : BuildInfo(); }
void setCacheDir(const std::string &dir) { g_cacheDirOverride = dir; g_cacheDirSet = true; }
void setDry(bool dry) { g_dryMesh = dry; }  // a different key: the mesh is rebuilt on the next query only if it changed
bool isDry() { return g_dryMesh; }

// The area of the nearest polygon under `p` (same level), 0 when no polygon lies under it.
static unsigned char areaAt(const Vec3f &p) {
    ensureBuilt();
    if (!g_built) return 0;
    UphillFilter f = makeFilter();
    float c[3]; toRc(p, c);
    float ext[3] = {kParams.radius, kParams.climb * 2, kParams.radius}, nearest[3];
    dtPolyRef ref = 0;
    if (dtStatusFailed(g_built->query->findNearestPoly(c, ext, &f, &ref, nearest)) || !ref) return 0;
    unsigned char area = 0;
    return dtStatusSucceed(g_built->nav->getPolyArea(ref, &area)) ? area : 0;
}

// True when the nearest polygon under `p` (same level) is water - the goal the party can only reach by swimming.
static bool pointIsWater(const Vec3f &p) { return areaAt(p) == AREA_WATER; }

bool pointIsLava(const Vec3f &p) { return areaAt(p) == AREA_LAVA; }

// A drop the engine charges fall damage for is taken only to actually get there - never merely to get closer
// (the house rule the balcony test encodes, and the one the Mad Necromancer's Lab pit needs).
Path findPath(const Vec3f &from, const Vec3f &to, const std::vector<HazardDisc> &hazards) {
    // walking through water drowns the party (census R4-out01-18), so a route is first sought on dry ground
    // only. The wet query runs only when the party itself stands in water or the goal is in water (swimming IS the job).
    Path safe = findPathWith(from, to, false, true, hazards);
    if (safe.found) return safe;
    Path hurt = findPathWith(from, to, true, true, hazards);
    if (hurt.found) return hurt;
    if (g_dryMesh || (safe.startOnMesh && !pointIsWater(to))) return safe;
    safe = findPathWith(from, to, false, false, hazards);
    if (safe.found) return safe;
    Path wetHurt = findPathWith(from, to, true, false, hazards);
    return wetHurt.found ? wetHurt : safe;
}

Path findPathSwimming(const Vec3f &from, const Vec3f &to, const std::vector<HazardDisc> &hazards) {
    Path safe = findPathWith(from, to, false, false, hazards);
    if (safe.found) return safe;
    Path hurt = findPathWith(from, to, true, false, hazards);
    return hurt.found ? hurt : safe;
}

bool sightClear(const Vec3f &from, const Vec3f &to) {
    ensureBuilt();
    if (!g_built) return false;
    dtNavMeshQuery *q = g_built->query;
    UphillFilter f = makeFilter();
    float s[3]; toRc(from, s);
    float sp[3];
    dtPolyRef sr = snapLevel(q, f, s, kParams.radius * 3, 256, kParams.climb, sp);
    if (!sr) return false;
    float e[3]; toRc(to, e);
    float t = 0, hitNormal[3];
    dtPolyRef visited[64]; int nvisited = 0;
    dtStatus st = q->raycast(sr, sp, e, &f, &t, hitNormal, visited, &nvisited, 64);
    if (dtStatusFailed(st)) return false;
    return t >= 1.0f - 1e-4f;
}

// Nearest walkable navmesh point near `p`, no path query - the same progressively-widening snap
// `findPath`'s own GOAL end uses (N5: "foot point = nearest walkable navmesh point in
// front of the door face"), exposed standalone so a caller can place a foot point without also
// needing a `from` position (an entrance table row is a per-map fact, not per-party-position).
SnapResult snapToMesh(const Vec3f &p) {
    SnapResult r;
    r.point = p;
    ensureBuilt();
    dtNavMeshQuery *q = g_built->query;
    UphillFilter f = makeFilter();
    const Params &prm = kParams;
    float e[3]; toRc(p, e);
    dtPolyRef er = 0; float ep[3];
    er = snapLevel(q, f, e, prm.radius * 3, 256, prm.climb, ep);
    if (!er) er = snapLevel(q, f, e, 512, 4096, prm.climb, ep);
    if (!er) er = snapLevel(q, f, e, 1536, 8192, prm.climb, ep);
    if (er) {
        r.onMesh = true;
        r.point = fromRc(ep);
    }
    return r;
}

void markBlockedAhead(const Vec3f &at, const Vec3f &toward) {
    if (!g_built) return;
    Vec3f d = toward - at; d.z = 0;
    float len = d.length();
    if (len < 1.0f) return;
    Vec3f ahead = at + d * (std::min(len, kParams.radius * 2.5f) / len);
    // remembered as a POINT, not a poly ref - the mesh is rebuilt whenever a door changes state (the key
    // carries every door), and a rebuild used to drop the refusal with it, so the search went back to the poly the
    // walker had just been refused on (the Troll Tomb ramp loop).
    if (!applyRefusal(*g_built, ahead)) return;
    g_refusals.push_back({levelOfKey(g_built->key), ahead});
    MM_INFO("[NavMesh] REFUSE poly ahead of ({:.0f},{:.0f},{:.0f}) - {} refused this walk", at.x, at.y, at.z, g_refusals.size());
}

void markBlockedPoint(const Vec3f &p) {
    if (!g_built || !applyRefusal(*g_built, p)) return;
    g_refusals.push_back({levelOfKey(g_built->key), p});
}

void markBlockedDoor(uint32_t doorId) {
    if (!g_built || uCurrentlyLoadedLevelType != LEVEL_INDOOR) return;
    auto pos = std::ranges::find(pIndoor->doors, doorId, &BLVDoor::doorId);
    if (pos == pIndoor->doors.end() || pos->numVertices == 0) return;
    const DoorBox bb = doorBox(*pos);
    // the polys under the slab and one party radius around it, as POINTS on a grid. Not remembered in `g_refusals`: the
    // refusal is about a CLOSED door, and the mesh is rebuilt the moment the door changes state - a lever that opens it later
    // must not find its doorway still expensive.
    const float pad = kParams.radius, step = 24.0f, z = bb.z1 + 32.0f;
    const float x0 = bb.x1 - pad, y0 = bb.y1 - pad;
    int refused = 0;
    for (int i = 0; x0 + i * step <= bb.x2 + pad; i++)
        for (int j = 0; y0 + j * step <= bb.y2 + pad; j++)
            refused += applyRefusal(*g_built, Vec3f(x0 + i * step, y0 + j * step, z)) ? 1 : 0;
    MM_INFO("[NavMesh] REFUSE door {} - {} polygon(s) under its slab made expensive", doorId, refused);
}

bool isLiftCarDoor(const BLVDoor &d) { return doorIsLiftCar(d); }

// a true car (a deck to stand on), as opposed to `isLiftCarDoor`, which also takes any vertical wall slab with a small cap.
bool isDeckCarDoor(const BLVDoor &d) { return doorHasDeck(d); }

int refusedCount() { return g_built ? static_cast<int>(g_built->refused.size()) : 0; }

void forgetRefusals() {
    g_refusals.clear();
    if (!g_built) return;
    for (auto &[r, a] : g_built->refused) g_built->nav->setPolyArea(r, a);
    g_built->refused.clear();
}

}  // namespace navmesh
