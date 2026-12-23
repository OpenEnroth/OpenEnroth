// SPDX-License-Identifier: MIT
// Part of the MM8 player program (project notes): the engine in serve mode, player-level commands only.
#pragma once
// Recast/Detour navmesh planner, built from the live level geometry (current door positions
// included) and queried as the only planner (N4: the MM8_NAV_PLANNER=old A/B fallback
// and the field walker's planner it selected are both gone).
#include <string>
#include <vector>

#include "Library/Geometry/Vec.h"

struct BLVDoor;

namespace navmesh {

struct Params {
    float cs = 12.0f;        // voxel size (indoor); outdoor uses csOutdoor
    float csOutdoor = 24.0f;
    float ch = 8.0f;
    float radius = 37.0f;    // Party::radius
    float height = 192.0f;   // gameplay.PartyHeight
    float climb = 40.0f;     // step the party can walk up without a riser wall stopping it
    float slopeDeg = 45.0f;
    float maxDrop = 2000.0f; // 0 = no drop links
};

struct BuildInfo {
    std::string key;
    int tiles = 0, polys = 0, dropLinks = 0, tris = 0;
    double buildMs = 0;
    bool fromCache = false;  // loaded from the disk cache, buildMs is the load time
};
void invalidate();
// overrides MM8_NAVMESH_CACHE_DIR for this process (empty = disk cache off).
void setCacheDir(const std::string &dir);
BuildInfo lastBuildInfo();  // the mesh currently held (default-constructed when none)

struct Path {
    bool found = false;           // reaches the goal polygon (not a partial result)
    bool startOnMesh = false, goalOnMesh = false;
    Vec3f startSnap{}, goalSnap{};
    std::vector<Vec3f> points;    // excluding the start point
    std::vector<bool> legIsDrop;  // parallel to points: the leg ENDING at points[i] is a drop link
    std::vector<bool> legIsJump;  // ...and the engine needed a jump to take it
    float length = 0;
    int steepClimbs = 0;  // stretches over terrain the engine does not climb, each the route's only way on
    double queryMs = 0;
    std::vector<uint32_t> doorsOnPath;  // closed doors (plain opener) the path crosses, nearest first
    std::vector<Vec3f> doorCrossings;   // parallel to doorsOnPath: where the path first enters that door's padded slab
    std::vector<bool> doorFaceOnly;     // parallel: true when only the slab's faces meet the path, not the door's rim vertices
    bool firstIsApproach = false;  // points[0] only brings the party back onto the mesh (not a corner)
};
// a disc the route keeps out of. Every polygon whose centre lies inside it is closed to the query.
// The polygons the route starts and ends on are always open.
struct HazardDisc {
    Vec3f center;
    float radius;
};

Path findPath(const Vec3f &from, const Vec3f &to, const std::vector<HazardDisc> &hazards = {});

// `findPath` seeks a dry route first (walking through water drowns the party) and takes water only when the
// party stands in it or the goal is in it. This is the swim-tolerant query: water is a cost, never a wall - for a caller
// that MEASURES the swim (the entrance table's reachable-on-foot verdict), not one that walks the route.
Path findPathSwimming(const Vec3f &from, const Vec3f &to, const std::vector<HazardDisc> &hazards = {});

// build the mesh with water UNWALKABLE (a party that cannot survive water - the walker used to find it
// out by drowning, measured Garrote Gorge hunt-set). A goal only reachable through water then comes back as a
// partial path (`found == false`). Set before a query; changing it selects another cached mesh key.
void setDry(bool dry);
bool isDry();  // the walker never jumps into water while the mesh is dry

// the floor under `p` burns (a lava face).
bool pointIsLava(const Vec3f &p);

// (N6): can the party walk a straight line from `from` to `to` without crossing a navmesh
// wall - a Detour raycast from `from`'s own snapped polygon, same storey (a target only reachable
// through an off-mesh drop/jump link, or behind a wall, comes back false). Lets the executor's pure-
// pursuit lookahead pick the FARTHEST path point actually in sight, not just the next one in the list.
bool sightClear(const Vec3f &from, const Vec3f &to);

// Nearest walkable point near `p` - a plain snap, no path query (N5).
struct SnapResult {
    bool onMesh = false;
    Vec3f point{};
};
SnapResult snapToMesh(const Vec3f &p);

// Learned refusal (ROS-style recovery): the polygon just ahead of `at` toward `toward` becomes expensive (a preference,
// never a wall) until forgetRefusals(). It survives a mesh rebuild (a door changing state) on the same level.
void markBlockedAhead(const Vec3f &at, const Vec3f &toward);
// the same learned refusal for the polygon AT `p` (a water entry the walker drowned in).
void markBlockedPoint(const Vec3f &p);
void forgetRefusals();
// the polygons under a CLOSED door's slab become expensive (a preference, never a wall), so a replan goes round when the
// mesh has another way. Dropped with the mesh when the door changes state.
void markBlockedDoor(uint32_t doorId);
// a door that travels vertically and carries a deck face (D31's car 71) - not a sliding wall door with a top cap.
bool isLiftCarDoor(const BLVDoor &d);
bool isDeckCarDoor(const BLVDoor &d);
int refusedCount();  // polygons currently refused on the built mesh

}  // namespace navmesh

// While true, `walkForward` holds the jump key through the burst (a navmesh link the engine only takes jumping).
extern bool g_navForceJump;
