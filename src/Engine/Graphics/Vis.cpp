#include "Engine/Graphics/Vis.h"

#include <cstdlib>
#include <algorithm>
#include <vector>
#include <optional>
#include <ranges>
#include <span>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/ActorSprites.h"
#include "Engine/Graphics/BillboardList.h"
#include "Engine/Graphics/BspRenderer.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/MonsterEnumFunctions.h"

#include "Library/Logger/Logger.h"

#include "Utility/Math/TrigLut.h"

static Vis_SelectionList Vis_static_sub_4C1944_stru_F8BDE8;

Vis_SelectionFilter vis_anything_filter = {
    VisObjectType_Sprite, OBJECT_None, 0, 0, ExcludeType}; // 00F93E30, "exclude nothing" matches every billboard.
Vis_SelectionFilter vis_face_filter = {
    VisObjectType_Face, OBJECT_None, -1, 0, None}; // 00F93E44
Vis_SelectionFilter vis_door_filter = {
    VisObjectType_Face, OBJECT_Door, static_cast<int>(FACE_CLICKABLE), static_cast<int>(FACE_EVENT_IS_HINT), None }; // 00F93E58
Vis_SelectionFilter vis_decoration_noevent_filter = {
    VisObjectType_Sprite, OBJECT_Decoration, -1, 0, ExclusionIfNoEvent}; // 00F93E6C

//----- (004C1026) --------------------------------------------------------
Vis_ObjectInfo *Vis::DetermineFacetIntersection(BLVFace *face, Pid pid, float pick_depth) {
    Vec3f rayOrigin, rayStep;

    // TODO(captainurist): function-local static, the returned pointer points into it. Return the result by value.
    static Vis_SelectionList SelectedPointersList; // stru_F8FE00
    SelectedPointersList.uSize = 0;

    RenderVertexSoft static_DetermineFacetIntersection_array_F8F200[64];

    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        if (!face->vertexIds.empty()) {
            for (int i = 0; i < face->vertexIds.size(); i++) {
                static_DetermineFacetIntersection_array_F8F200[i]
                    .vWorldPosition.x =
                    (float)pIndoor->vertices[face->vertexIds[i]].x;
                static_DetermineFacetIntersection_array_F8F200[i]
                    .vWorldPosition.y =
                    (float)pIndoor->vertices[face->vertexIds[i]].y;
                static_DetermineFacetIntersection_array_F8F200[i]
                    .vWorldPosition.z =
                    (float)pIndoor->vertices[face->vertexIds[i]].z;
            }
        }
    } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        for (unsigned i = 0; i < face->vertexIds.size(); ++i)
            static_DetermineFacetIntersection_array_F8F200[i].vWorldPosition = pOutdoor->vertices[face->vertexIds[i]];
    } else {
        assert(false);
    }

    pCamera3D->ViewTransform(
        static_DetermineFacetIntersection_array_F8F200, face->vertexIds.size());
    pCamera3D->Project(static_DetermineFacetIntersection_array_F8F200,
                              face->vertexIds.size(), 1);

    SortVectors_x(static_DetermineFacetIntersection_array_F8F200, 0,
                  face->vertexIds.size() - 1);
    if (static_DetermineFacetIntersection_array_F8F200[0].vWorldViewPosition.x >
        pick_depth)
        return nullptr;

    float screenspace_center_x, screenspace_center_y;
    GetPolygonScreenSpaceCenter(static_DetermineFacetIntersection_array_F8F200,
                                face->vertexIds.size(), &screenspace_center_x,
                                &screenspace_center_y);
    if (IsPolygonOccludedByBillboard(
            static_DetermineFacetIntersection_array_F8F200, face->vertexIds.size(),
            screenspace_center_x, screenspace_center_y))
        return nullptr;

    CastPickRay(screenspace_center_x, screenspace_center_y, pick_depth, &rayOrigin, &rayStep);

    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        PickOutdoorFaces_Mouse(pick_depth, rayOrigin, rayStep, &SelectedPointersList,
                               &vis_face_filter, true);
    } else if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        PickIndoorFaces_Mouse(pick_depth, rayOrigin, rayStep, &SelectedPointersList,
                              &vis_face_filter);
    } else {
        assert(false);
    }

    SelectedPointersList.create_object_pointers();
    SelectedPointersList.sort_object_pointers();
    if (!SelectedPointersList.uSize) return nullptr;

    if (!SelectedPointersList.SelectionPointers(VisObjectType_Face, pid))
        return nullptr;

    if (SelectedPointersList.uSize) {
        return SelectedPointersList.object_pointers[0];
    } else {
        return nullptr;
    }
}
// F91E08: using guessed type char
// static_DetermineFacetIntersection_byte_F91E08__init_flags;

/**
 * Outdoors, a monster is drawn when any part of its picture is in the view. It used to be drawn only when its body was,
 * and that was a bug, because big monsters vanished at the edge of the view. Picking without pointing still goes by the
 * body, so that Space, the attack key and spells pick the same targets as before the fix. This also keeps them from
 * picking a monster beside the view that has only transparent pixels in it.
 *
 * TODO(captainurist): do we want to change picking too? If only a dragon's wing is in the view, the player can attack
 *                     the dragon with the mouse on the wing. With the mouse elsewhere the attack key doesn't reach it,
 *                     and mass spells never do. Not sure what a better rule is. Maybe at least one opaque pixel in the
 *                     view? That would also work indoors, where a monster can be picked by its transparent pixels.
 *
 * @param pid                           Object that has a picture in the view.
 * @return                              Whether it can be picked without pointing at it.
 */
static bool isPickableWithoutPointing(Pid pid) {
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR || pid.type() != OBJECT_Actor)
        return true; // Only monsters outdoors are checked by their body. For everything else a picture in the view is enough.
    const Actor &actor = pActors[pid.id()];
    return IsCylinderInFrustum(actor.pos, actor.radius);
}

//----- (004C12C3) --------------------------------------------------------
bool Vis::IsPolygonOccludedByBillboard(RenderVertexSoft *vertices,
                                       int num_vertices, float x, float y) {
    int v13 = -1;
    // v5 = 0;

    std::span<const RenderBillboard> sprites = engine->_billboardList->sprites();
    std::span<const RenderBillboardD3D *const> billboards = engine->_billboardList->billboards();
    for (int i = billboards.size() - 1; i >= 0; --i) { // Nearest first.
        const RenderBillboardD3D *billboard = billboards[i];
        if (IsPointInsideD3DBillboard(billboard, x, y)) {
            if (!isPickableWithoutPointing(sprites[billboard->sParentBillboardID].object_pid))
                continue; // Space can't pick this monster, so it shouldn't hide a door from Space either.

            if (v13 == -1) {
                v13 = i;
            } else if (sprites[billboard->sParentBillboardID].view_space_z <
                     sprites[billboards[v13]->sParentBillboardID].view_space_z) {
                v13 = i;
            }
        }
    }

    if (v13 == -1) return false;

    // v7 = 3.4028235e38;
    float min_x = FLT_MAX;
    // a4a = 3.4028235e38;
    float min_y = FLT_MAX;
    // a3a = -3.4028235e38;
    float max_x = -FLT_MAX;
    // thisb = -3.4028235e38;
    float max_y = -FLT_MAX;
    for (int i = 0; i < num_vertices; ++i) {
        RenderVertexSoft *v = &vertices[i];

        if (v->vWorldViewProj.x < min_x) min_x = v->vWorldViewProj.x;
        if (v->vWorldViewProj.x > max_x) max_x = v->vWorldViewProj.x;

        if (v->vWorldViewProj.y < min_y) min_y = v->vWorldViewProj.y;
        if (v->vWorldViewProj.y > max_y) max_y = v->vWorldViewProj.y;
    }
    // //--------------------------------

    if (min_x < billboards[v13]->pQuads[0].pos.x ||
        billboards[v13]->pQuads[0].pos.y > min_y ||
        billboards[v13]->pQuads[3].pos.x < max_x ||
        billboards[v13]->pQuads[1].pos.y < max_y)
        return false;

    return true;
}

//----- (004C1417) --------------------------------------------------------
void Vis::GetPolygonCenter(RenderVertexD3D3 *pVertices,
                           unsigned int uNumVertices, float *pCenterX,
                           float *pCenterY) {
    std::array<RenderVertexD3D3, 64> unk_F8EA00;

    assert(uNumVertices <= unk_F8EA00.size());
    std::copy(pVertices, pVertices + uNumVertices, unk_F8EA00.begin());

    SortVerticesByX(unk_F8EA00.data(), 0, uNumVertices - 1);
    *pCenterX =
        (unk_F8EA00[uNumVertices - 1].pos.x - unk_F8EA00[0].pos.x) * 0.5 +
        unk_F8EA00[0].pos.x;

    SortVerticesByY(unk_F8EA00.data(), 0, uNumVertices - 1);
    *pCenterY =
        (unk_F8EA00[uNumVertices - 1].pos.y - unk_F8EA00[0].pos.y) * 0.5 +
        unk_F8EA00[0].pos.y;
}

//----- (004C1495) --------------------------------------------------------
void Vis::GetPolygonScreenSpaceCenter(RenderVertexSoft *vertices,
                                      int num_vertices, float *out_center_x,
                                      float *out_center_y) {
    std::array<RenderVertexSoft, 64> array_F8DDF8;
    assert(num_vertices <= array_F8DDF8.size());
    std::copy(vertices, vertices + num_vertices, array_F8DDF8.begin());

    SortByScreenSpaceX(array_F8DDF8.data(), 0, num_vertices - 1);
    *out_center_x =
        (array_F8DDF8[num_vertices - 1].vWorldViewProj.x -
         array_F8DDF8[0].vWorldViewProj.x) *
        0.5 +
        array_F8DDF8[0].vWorldViewProj.x;

    SortByScreenSpaceY(array_F8DDF8.data(), 0, num_vertices - 1);
    *out_center_y =
        (array_F8DDF8[num_vertices - 1].vWorldViewProj.y -
         array_F8DDF8[0].vWorldViewProj.y) *
        0.5 +
        array_F8DDF8[0].vWorldViewProj.y;
}

//----- (004C1542) --------------------------------------------------------
void Vis::PickBillboards_Mouse(float fPickDepth, float fX, float fY,
                               Vis_SelectionList *list,
                               Vis_SelectionFilter *filter) {
    std::span<const RenderBillboardD3D *const> billboards = engine->_billboardList->billboards();
    for (int i = billboards.size() - 1; i >= 0; --i) { // Nearest first.
        const RenderBillboardD3D *d3d_billboard = billboards[i];
        if (isBillboardPartOfSelection(i, filter) && IsPointInsideD3DBillboard(d3d_billboard, fX, fY)) {
            const RenderBillboard *billboard = &engine->_billboardList->sprites()[d3d_billboard->sParentBillboardID];
            if (isBillboardInSight(fPickDepth, *billboard)) {
                Pid pid = billboard->object_pid;
                if (pid.type() == OBJECT_Sprite && pSpriteObjects[pid.id()].uObjectDescID == 0)
                    continue; // Sprite object already removed.

                list->AddObject(VisObjectType_Sprite, billboard->view_space_z, billboard->object_pid);
            }
        }
    }
}

//----- (004C1607) --------------------------------------------------------
bool Vis::IsPointInsideD3DBillboard(const RenderBillboardD3D *billboard, float x, float y) {
    /*Not the original implementation.
    This function is redone to use GrayFace's mouse pick implementation to take
    only the visible
    parts of billboards into account - I don't really have too much of an idea
    how it actually works*/

    if (billboard->sParentBillboardID == -1) return false;

    float drX = billboard->pQuads[0].pos.x;
    float drW = billboard->pQuads[3].pos.x - drX;
    float drY = billboard->pQuads[0].pos.y;
    float drH = billboard->pQuads[1].pos.y - drY;

    // simple bounds check
    if (x > drX && x > billboard->pQuads[3].pos.x) return false;
    if (x < drX && x < billboard->pQuads[3].pos.x) return false;
    if (y > drY && y > billboard->pQuads[1].pos.y) return false;
    if (y < drY && y < billboard->pQuads[1].pos.y) return false;

    // for small items dont bother with the per pixel checks
    if (std::abs(drH) < 5 || std::abs(drW) < 5)
        return true;

    RgbaImageView rgba = billboard->texture->rgba();

    int sx = rgba.width() * (x - drX) / drW;
    int sy = rgba.height() * (y - drY) / drH;

    if (sx < 0 || sx >= rgba.width()) return false;
    if (sy < 0 || sy >= rgba.height()) return false;

    return rgba[sy][sx] != Color();
}

//----- (004C16B4) --------------------------------------------------------
void Vis::PickIndoorFaces_Mouse(float fDepth, const Vec3f &rayOrigin, const Vec3f &rayStep,
                                Vis_SelectionList *list,
                                Vis_SelectionFilter *filter) {
    RenderVertexSoft a1;

    // clear the debug attribute
    for (auto &face : pIndoor->faces)
        face.attributes &= ~FACE_OUTLINED;

    for (int i = 0; i < pBspRenderer->num_faces; ++i) {
        int faceId = pBspRenderer->faces[i].uFaceID;
        BLVFace *face = &pIndoor->faces[faceId];

        if (isFacePartOfSelection(face, filter)) {
            if (Intersect_Ray_Face(rayOrigin, rayStep, &a1, face, 0xFFFFFFFFu)) {
                pCamera3D->ViewTransform(&a1, 1);
                list->AddObject(VisObjectType_Face, a1.vWorldViewPosition.x, Pid(OBJECT_Face, faceId));
                if (engine->config->debug.ShowPickedFace.value())
                    face->attributes |= FACE_OUTLINED;
            }
        }
    }
}

bool IsBModelVisible(BSPModel *model, int reachable_depth, bool *reachable) {
    float rayx = model->boundingCenter.x - pCamera3D->vCameraPos.x;
    float rayy = model->boundingCenter.y - pCamera3D->vCameraPos.y;
    float dist = Vec2f(rayx, rayy).length();
    *reachable = false;
    if (dist < model->boundingRadius + reachable_depth) *reachable = true;

    // to avoid small objects not showing up give a more generous radius
    float radius = model->boundingRadius;
    if (radius < 512.0f) radius = 512.0f;

    return IsSphereInFrustum(model->boundingCenter, radius);
}

bool IsSphereInFrustum(Vec3f center, float radius, Planef *frustum) {
    // center must be within all four of the camera frustum planes to be visible
    Vec3f planenormal;
    float planedist = 0;
    for (int i = 0; i < FRUSTUM_PLANE_COUNT; i++) {
        if (frustum) {
            planenormal = frustum[i].normal;
            planedist = -frustum[i].dist;
        } else { // use camera frustum
            planenormal.x = pCamera3D->FrustumPlanes[i].x;
            planenormal.y = pCamera3D->FrustumPlanes[i].y;
            planenormal.z = pCamera3D->FrustumPlanes[i].z;
            planedist = pCamera3D->FrustumPlanes[i].w;
        }

        if ((dot(center, planenormal) - planedist) < -radius)
            return false;
    }

    return true;
}

bool IsCylinderInFrustum(Vec3f center, float radius) {
    // center must be within left / right frustum planes to be visible
    for (int i = 0; i < 2; i++) {
        Vec3f planenormal{ pCamera3D->FrustumPlanes[i].x, pCamera3D->FrustumPlanes[i].y, pCamera3D->FrustumPlanes[i].z };
        float planedist = pCamera3D->FrustumPlanes[i].w;
        if ((dot(center, planenormal) - planedist) < -radius)
            return false;
    }
    return true;
}

void Vis::PickOutdoorFaces_Mouse(float fDepth, const Vec3f &rayOrigin, const Vec3f &rayStep,
                                 Vis_SelectionList *list,
                                 Vis_SelectionFilter *filter,
                                 bool only_reachable) {
    if (!pOutdoor) return;

    for (BSPModel &model : pOutdoor->pBModels) {
        bool reachable;
        if (!IsBModelVisible(&model, fDepth, &reachable))
            continue;
        if (!reachable && only_reachable)
            continue;

        for (int faceId : model.faces) {
            BLVFace &face = pOutdoor->faces[faceId];
            face.attributes &= ~FACE_OUTLINED;

            if (isFacePartOfSelection(&face, filter)) {
                RenderVertexSoft intersection;
                if (Intersect_Ray_Face(rayOrigin, rayStep, &intersection,
                                       &face, model.index)) {
                    pCamera3D->ViewTransform(&intersection, 1);
                    // int v13 = fixpoint_from_float(/*v12,
                    // */intersection.vWorldViewPosition.x); v13 &= 0xFFFF0000;
                    // v13 += Pid(OBJECT_Face, j | (i << 6));
                    Pid pid = Pid::face(face.faceId);
                    list->AddObject(VisObjectType_Face, intersection.vWorldViewPosition.x, pid);

                    if (engine->config->debug.ShowPickedFace.value())
                        face.attributes |= FACE_OUTLINED;
                }
            }
        }
    }
}

//----- (004C1944) --------------------------------------------------------
Pid Vis::PickClosestActor(ObjectType object_type, unsigned int pick_depth,
                                     VisSelectFlags select_flags, int not_at_ai_state, int at_ai_state) {
    Vis_SelectionFilter selectionFilter;

    Vis_SelectionList Vis_static_sub_4C1944_stru_F8BDE8;

    selectionFilter.vis_object_type = VisObjectType_Sprite;
    selectionFilter.object_type = object_type;
    selectionFilter.at_ai_state = at_ai_state;
    selectionFilter.no_at_ai_state = not_at_ai_state;
    selectionFilter.select_flags = select_flags;
    Vis_static_sub_4C1944_stru_F8BDE8.uSize = 0;
    PickBillboards_Keyboard(pick_depth, &Vis_static_sub_4C1944_stru_F8BDE8,
                            &selectionFilter);
    Vis_static_sub_4C1944_stru_F8BDE8.create_object_pointers(Vis_SelectionList::Unique);
    Vis_static_sub_4C1944_stru_F8BDE8.sort_object_pointers();

    if (!Vis_static_sub_4C1944_stru_F8BDE8.uSize) return Pid();
    return Vis_static_sub_4C1944_stru_F8BDE8.object_pointers[0]->object_pid;
}

std::vector<Actor *> Vis::getActorsInViewport(int depth) {
    // TODO(captainurist): a getter shouldn't update the camera and the visible sectors. Do it right before the game
    //                     loop calls `castSpell()`.
    engine->updateCamera(); // Mouse look may have turned the party since the last frame.
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR)
        updateVisibleSectors();

    std::vector<std::pair<int, int>> foundActors; // Distance along the view and actor id.
    for (Actor &actor : pActors) {
        if (actor.aiState == Dead || actor.aiState == Dying || actor.aiState == Removed || actor.aiState == Disabled || actor.aiState == Materializing)
            continue;
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && !pBspRenderer->isSectorVisible(actor.sectorId))
            continue;

        std::optional<RenderBillboard> billboard = projectActor(actor);
        if (billboard && isPickableWithoutPointing(Pid(OBJECT_Actor, actor.id)) && isBillboardInSight(depth, *billboard))
            foundActors.emplace_back(billboard->view_space_z, actor.id);
    }

    std::ranges::sort(foundActors); // The order decides which monster gets which roll.
    return foundActors | std::views::transform([](const auto &pair) { return &pActors[pair.second]; }) | std::ranges::to<std::vector>();
}

// depth sort
//----- (004C1ABA) --------------------------------------------------------
void Vis::SortVectors_x(RenderVertexSoft *pArray, int start, int end) {
    auto cmp = [](const RenderVertexSoft &l, const RenderVertexSoft &r) {
        return l.vWorldViewPosition.x < r.vWorldViewPosition.x;
    };
    std::stable_sort(pArray + start, pArray + end + 1, cmp);
}

//----- (004C1BAA) --------------------------------------------------------
Vis_PIDAndDepth Vis::get_object_zbuf_val(Vis_ObjectInfo *info) {
    switch (info->object_type) {
        case VisObjectType_Sprite:
        case VisObjectType_Face: {
            Vis_PIDAndDepth result;
            result.depth = info->depth;
            result.pid = info->object_pid;
            return result;
        }

        default:
            MM_WARNING("Undefined type requested for: CVis::get_object_zbuf_val()");
            return Vis_PIDAndDepth();
    }
}

//----- (004C1C0C) --------------------------------------------------------
bool Vis::Intersect_Ray_Face(const Vec3f &origin, const Vec3f &step,
                             RenderVertexSoft *Intersection, BLVFace *pFace,
                             signed int pBModelID) {
    if (pFace->isPortal() || pFace->Invisible())
        return false;

    // c1 = -d-(n*p0)
    float c1 = -pFace->facePlane.signedDistanceTo(origin);
    if (c1 > 0)
        return false;

    // c2 = n*u
    float c2 = dot(pFace->facePlane.normal, step);
    if (fuzzyIsNull(c2))
        return false; // Ray is parallel to face plane.

    // t = -d-(n*p0)/n*u
    float t = c1 / c2; // How far is crossing the line in percent for 0 to 1
    if (t < 0 || t > 1)
        return false;

    // p(t) = p0 + tu;
    Intersection->vWorldPosition = origin + t * step;

    if (!CheckIntersectFace(pFace, Intersection->vWorldPosition, pBModelID))
        return false;

    return true;
}

//----- (004C1D2B) --------------------------------------------------------
bool Vis::CheckIntersectFace(BLVFace *pFace, Vec3f IntersectPoint, signed int sModelID) {
    if (!pFace->boundingBox.contains(IntersectPoint))
        return false;

    // sModelID == -1 means we're indoor, and -1 == MODEL_INDOOR, so this call just works.
    if (!pFace->Contains(IntersectPoint, sModelID))
        return false;

    return true;
    /*
      int v5;
      bool v6;
      signed int v10;
      int v11;
      signed int v12;
      int64_t v13;
      signed int result;
      int v15;
      signed int v16;

      int a = 0, b = 0;

      if (IntersectPoint.x < pFace->pBounding.x1 || IntersectPoint.x >
    pFace->pBounding.x2 || IntersectPoint.y < pFace->pBounding.y1 ||
    IntersectPoint.y > pFace->pBounding.y2 || IntersectPoint.z <
    pFace->pBounding.z1 || IntersectPoint.z > pFace->pBounding.z2 ) return
    false;

      pFace->uAttributes |= 0x80000000;

      if (uModelID != -1)
        ODM_CreateIntersectFacesVertexCoordList(&a, &b,
    intersect_face_vertex_coords_list_a, intersect_face_vertex_coords_list_b,
                                    &IntersectPoint, pFace, uModelID);
      else
        BLV_CreateIntersectFacesVertexCoordList(&a, &b,
    intersect_face_vertex_coords_list_a, intersect_face_vertex_coords_list_b,
                                      &IntersectPoint, pFace);
      v5 = 2 * pFace->uNumVertices;
      v16 = 0;
      intersect_face_vertex_coords_list_a[v5] =
    intersect_face_vertex_coords_list_a[0];
      intersect_face_vertex_coords_list_b[v5] =
    intersect_face_vertex_coords_list_b[0]; v6 =
    intersect_face_vertex_coords_list_b[0] >= b; if (v5 <= 0) return false; for
    ( unsigned i = 0; i < v5; ++i )
      {
        if ( v16 >= 2 )
          break;
        if ( v6 ^ intersect_face_vertex_coords_list_b[i + 1] >= b )
        {
          if ( intersect_face_vertex_coords_list_a[i + 1] >= a )
            v10 = 0;
          else
            v10 = 2;
          v11 = v10 | intersect_face_vertex_coords_list_a[i] < a;
          if ( v11 != 3 )
          {
            if ( !v11
              || (v12 = intersect_face_vertex_coords_list_a[i + 1] -
    intersect_face_vertex_coords_list_a[i], LODWORD(v13) = v12 << 16,
                  HIDWORD(v13) = v12 >> 16,
                  intersect_face_vertex_coords_list_a[i]
                + ((signed int)(((uint64_t)(v13 /
    (intersect_face_vertex_coords_list_b[i + 1] -
    intersect_face_vertex_coords_list_b[i])
                                                  * (signed int)((b -
    intersect_face_vertex_coords_list_b[i]) << 16)) >> 16) + 32768) >> 16) >= a)
    )
              ++v16;
          }
        }
        v6 = intersect_face_vertex_coords_list_b[i + 1] >= b;
      }
      result = true;
      if ( v16 != 1 )
        result = false;
      return result;
    }*/
}

//----- (0046A0A1) --------------------------------------------------------
int UnprojectX(int x) {
    return TrigLUT.atan2(pCamera3D->ViewPlaneDistPixels, pViewport.center().x - x);
}

//----- (0046A0F6) --------------------------------------------------------
int UnprojectY(int y) {
    return TrigLUT.atan2(pCamera3D->ViewPlaneDistPixels, pViewport.center().y - y);
}

//----- (004C248E) --------------------------------------------------------
void Vis::CastPickRay(float fMouseX, float fMouseY, float fPickDepth, Vec3f *origin, Vec3f *step) {
    origin->z = pCamera3D->vCameraPos.z;
    origin->x = pCamera3D->vCameraPos.x;
    origin->y = pCamera3D->vCameraPos.y;

    int yawAngle = (pCamera3D->_viewYaw + UnprojectX(fMouseX)) & TrigLUT.uDoublePiMask;
    int pitchAngle = (-pCamera3D->_viewPitch + UnprojectY(fMouseY)) & TrigLUT.uDoublePiMask;
    *step = Vec3f::fromPolar(fPickDepth, yawAngle, pitchAngle);
}

//----- (004C2551) --------------------------------------------------------
Vis_ObjectInfo *Vis_SelectionList::SelectionPointers(VisObjectType pVisObjectType,
                                                     Pid pid) {
    if (this->uSize > 0) {
        for (unsigned i = 0; i < this->uSize; ++i)
            if (this->object_pool[i].object_type == pVisObjectType && this->object_pool[i].object_pid == pid)
                return &this->object_pool[i];
    }
    return nullptr;
}

//----- (004C2591) --------------------------------------------------------
void Vis_SelectionList::create_object_pointers(PointerCreationType type) {
    switch (type) {
        case All: {
            for (unsigned i = 0; i < uSize; ++i)
                object_pointers[i] = &object_pool[i];
        } break;

        case Unique: // seems quite retarted; the inner if condition will never
                     // trigger, since we compare pointers, not values.
                     // pointers will always be unique
        {            // but it may be decompilation error thou
            bool create = true;

            for (unsigned i = 0; i < uSize; ++i) {
                for (unsigned j = 0; j < i; ++j) {
                    if (object_pointers[j] == &object_pool[i]) {
                        create = false;
                        break;
                    }
                }

                if (create) object_pointers[i] = &object_pool[i];
            }
        } break;

        default:
            MM_WARNING("Unknown pointer creation flag passed to ::create_object_pointers()");
    }
}

//----- (004C264A) --------------------------------------------------------
void Vis_SelectionList::sort_object_pointers() {
    auto cmp = [](Vis_ObjectInfo *l, Vis_ObjectInfo *r) {
        return l->depth < r->depth;
    };
    std::stable_sort(object_pointers.data(), object_pointers.data() + uSize, cmp);
}

//----- (004C26D0) --------------------------------------------------------
void Vis::SortVerticesByX(RenderVertexD3D3 *pArray, unsigned int uStart, unsigned int uEnd) {
    auto cmp = [](const RenderVertexD3D3 &l, const RenderVertexD3D3 &r) {
        return l.pos.x < r.pos.x;
    };
    std::stable_sort(pArray + uStart, pArray + uEnd + 1, cmp);
}

//----- (004C27AD) --------------------------------------------------------
void Vis::SortVerticesByY(RenderVertexD3D3 *pArray, unsigned int uStart, unsigned int uEnd) {
    auto cmp = [](const RenderVertexD3D3 &l, const RenderVertexD3D3 &r) {
        return l.pos.y < r.pos.y;
    };
    std::stable_sort(pArray + uStart, pArray + uEnd + 1, cmp);
}

//----- (004C288E) --------------------------------------------------------
void Vis::SortByScreenSpaceX(RenderVertexSoft *pArray, int start, int end) {
    auto cmp = [](const RenderVertexSoft &l, const RenderVertexSoft &r) {
        return l.vWorldViewProj.x < r.vWorldViewProj.x;
    };
    std::stable_sort(pArray + start, pArray + end + 1, cmp);
}

//----- (004C297E) --------------------------------------------------------
void Vis::SortByScreenSpaceY(RenderVertexSoft *pArray, int start, int end) {
    auto cmp = [](const RenderVertexSoft &l, const RenderVertexSoft &r) {
        return l.vWorldViewProj.y < r.vWorldViewProj.y;
    };
    std::stable_sort(pArray + start, pArray + end + 1, cmp);
}

//----- (004C05CC) --------------------------------------------------------
Vis_PIDAndDepth Vis::PickKeyboard(float pick_depth, Vis_SelectionFilter *sprite_filter, Vis_SelectionFilter *face_filter) {
    _selectionList.uSize = 0;

    PickBillboards_Keyboard(pick_depth, &_selectionList, sprite_filter);
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        PickIndoorFaces_Keyboard(pick_depth, &_selectionList, face_filter);
    } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        PickOutdoorFaces_Keyboard(pick_depth, &_selectionList, face_filter);
    } else {
        assert(false);
    }

    _selectionList.create_object_pointers(Vis_SelectionList::Unique);
    _selectionList.sort_object_pointers();

    if (!_selectionList.uSize)
        return Vis_PIDAndDepth();
    return get_object_zbuf_val(_selectionList.object_pointers[0]);
}

//----- (004C0646) --------------------------------------------------------
Vis_PIDAndDepth Vis::PickMouse(float fDepth, float fMouseX, float fMouseY,
                               Vis_SelectionFilter *sprite_filter, Vis_SelectionFilter *face_filter) {
    _selectionList.uSize = 0;

    Vec3f rayOrigin, rayStep;
    CastPickRay(fMouseX, fMouseY, fDepth, &rayOrigin, &rayStep);

    // log->Info("Sx: {}, Sy: {}, Sz: {} \n Fx: {}, Fy: {}, Fz: {}",
    //     pMouseRay->vWorldPosition.x, pMouseRay->vWorldPosition.y, pMouseRay->vWorldPosition.z,
    //     (pMouseRay+1)->vWorldPosition.x, (pMouseRay + 1)->vWorldPosition.y, (pMouseRay + 1)->vWorldPosition.z);

    PickBillboards_Mouse(fDepth, fMouseX, fMouseY, &_selectionList, sprite_filter);

    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        PickIndoorFaces_Mouse(fDepth, rayOrigin, rayStep, &_selectionList, face_filter);
    } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        PickOutdoorFaces_Mouse(fDepth, rayOrigin, rayStep, &_selectionList, face_filter, false);
    } else {
        MM_WARNING("Picking mouse in undefined level"); // picking in main menu is
                                                        // default (buggy) game
                                                        // behaviour. should've
                                                        // returned false in
                                                        // Game::PickMouse
        return Vis_PIDAndDepth();
    }
    _selectionList.create_object_pointers(Vis_SelectionList::All);
    _selectionList.sort_object_pointers();

    if (!_selectionList.uSize)
        return Vis_PIDAndDepth();
    return get_object_zbuf_val(_selectionList.object_pointers[0]);
}

//----- (004C06F8) --------------------------------------------------------
void Vis::PickBillboards_Keyboard(float pick_depth, Vis_SelectionList *list,
                                  Vis_SelectionFilter *filter) {
    std::span<const RenderBillboardD3D *const> billboards = engine->_billboardList->billboards();
    for (int i = billboards.size() - 1; i >= 0; --i) { // Nearest first.
        int billboardId = billboards[i]->sParentBillboardID;
        if (billboardId == -1)
            continue; // E.g. a spell particle.

        if (isBillboardPartOfSelection(i, filter)) {
            const RenderBillboard *billboard = &engine->_billboardList->sprites()[billboardId];
            if (isPickableWithoutPointing(billboard->object_pid) && isBillboardInSight(pick_depth, *billboard))
                list->AddObject(VisObjectType_Sprite, billboard->view_space_z, billboard->object_pid);
        }
    }
}

// tests the object against selection filter to determine whether it can be
// picked or not
//----- (004C0791) --------------------------------------------------------
bool Vis::isBillboardPartOfSelection(int billboardId, Vis_SelectionFilter *filter) {
    if (filter->vis_object_type == VisObjectType_Any)
        return true;
    assert(filter->vis_object_type == VisObjectType_Sprite);

    int parentBillboardId = engine->_billboardList->billboards()[billboardId]->sParentBillboardID;

    if (parentBillboardId == -1)
        return false;

    // v5 = filter->select_flags;
    Pid pid = engine->_billboardList->sprites()[parentBillboardId].object_pid;
    int object_idx = pid.id();
    ObjectType object_type = pid.type();
    if (filter->select_flags & ExcludeType)
        return object_type != filter->object_type;
    if (filter->select_flags & ExclusionIfNoEvent) {
        if (object_type != filter->object_type) return true;
        if (filter->object_type != OBJECT_Decoration) {
            MM_WARNING("Unsupported \"exclusion if no event\" type in CVis::isBillboardPartOfSelection");
            return true;
        }
        if (pLevelDecorations[object_idx].uCog ||
            pLevelDecorations[object_idx].uEventID)
            return true;
        return pLevelDecorations[object_idx].IsInteractive();
    }
    if (object_type == filter->object_type) {
        if (object_type != OBJECT_Actor) {
            MM_WARNING("Default case reached in VIS");
            return true;
        }

        // v10 = &pActors[object_idx];
        int aiState = 1 << static_cast<int>(pActors[object_idx].aiState); // TODO(captainurist): Flags.

        if (aiState & filter->no_at_ai_state)
            return false;
        if (!(aiState & filter->at_ai_state))
            return false;

        auto only_target_undead = filter->select_flags & TargetUndead;
        auto target_not_undead = supertypeForMonsterId(pActors[object_idx].monsterInfo.id) != MONSTER_SUPERTYPE_UNDEAD;

        if (only_target_undead && target_not_undead)
            return false;

        if (!(filter->select_flags & VisSelectFlags_1))
            return true;

        auto relation = pActors[object_idx].GetActorsRelation(nullptr);
        if (relation == HOSTILITY_FRIENDLY) return false;
        return true;
    }

    return false;
}

bool Vis::isFacePartOfSelection(BLVFace *bvlFace, Vis_SelectionFilter *filter) {
    assert(bvlFace);

    if (filter->vis_object_type == VisObjectType_Any)
        return true;
    assert(filter->vis_object_type == VisObjectType_Face);

    FaceAttributes face_attrib = bvlFace->attributes;
    bool no_event = bvlFace->eventId == 0;

    if (filter->object_type != OBJECT_Door) return true;

    FaceAttributes invalid_face_attrib = face_attrib & FaceAttributes(filter->no_at_ai_state);
    if (no_event || invalid_face_attrib) // face_attrib = 0x2009408 incorrect
        return false;
    return face_attrib & FaceAttributes(filter->at_ai_state);
}

bool Vis::isBillboardInSight(float depth, const RenderBillboard &billboard) {
    // Too deep so never hit anyway
    if (billboard.view_space_z > depth)
        return false;

    // billboard will be visible somewhere on screen - clamp billboard corners to screen viewport
    float halfWidth = billboard.sprite->width() / 2 * billboard.screenspace_projection_factor.x;
    float height = billboard.sprite->height() * billboard.screenspace_projection_factor.y;
    float bbVisibleLeft = std::clamp(billboard.screenPos.x - halfWidth, (float)pViewport.x, (float)(pViewport.x + pViewport.w - 1));
    float bbVisibleRight = std::clamp(billboard.screenPos.x + halfWidth, (float)pViewport.x, (float)(pViewport.x + pViewport.w - 1));
    float bbVisibleTop = std::clamp(billboard.screenPos.y - height, (float)pViewport.y, (float)(pViewport.y + pViewport.h - 1));
    float bbVisibleBottom = std::clamp(billboard.screenPos.y, (float)pViewport.y, (float)(pViewport.y + pViewport.h - 1));

    // test visible polygon center first
    float test_x = (bbVisibleLeft + bbVisibleRight) * 0.5f;
    float test_y = (bbVisibleTop + bbVisibleBottom) * 0.5f;
    if (DoesRayMissLevelGeom(test_x, test_y, depth, billboard.view_space_z))
        return true;

    // test visible four corners of quad
    if (DoesRayMissLevelGeom(bbVisibleLeft, bbVisibleTop, depth, billboard.view_space_z) ||
        DoesRayMissLevelGeom(bbVisibleLeft, bbVisibleBottom, depth, billboard.view_space_z) ||
        DoesRayMissLevelGeom(bbVisibleRight, bbVisibleTop, depth, billboard.view_space_z) ||
        DoesRayMissLevelGeom(bbVisibleRight, bbVisibleBottom, depth, billboard.view_space_z))
        return true;

    // test visible center bottom
    return DoesRayMissLevelGeom(test_x, bbVisibleBottom, depth, billboard.view_space_z);
}

bool Vis::DoesRayMissLevelGeom(float test_x, float test_y, float fDepth, float fTestDepth) {
    Vec3f rayOrigin, rayStep;
    Vec3f rayOrigin2, rayStep2;
    Vis_SelectionList Vis_static_stru_F91E10;
    Vis_static_stru_F91E10.uSize = 0;

    CastPickRay(test_x, test_y, fDepth, &rayOrigin2, &rayStep2);
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        PickIndoorFaces_Mouse(fDepth, rayOrigin2, rayStep2, &Vis_static_stru_F91E10, &vis_face_filter);
    } else {
        PickOutdoorFaces_Mouse(fDepth, rayOrigin2, rayStep2, &Vis_static_stru_F91E10, &vis_face_filter, false);
    }
    Vis_static_stru_F91E10.create_object_pointers();
    Vis_static_stru_F91E10.sort_object_pointers();

    if (!Vis_static_stru_F91E10.uSize)
        return true;
    if (Vis_static_stru_F91E10.object_pointers[0]->depth > fTestDepth)
        return true;

    return false;
}

//----- (004C0D32) --------------------------------------------------------
void Vis::PickIndoorFaces_Keyboard(float pick_depth, Vis_SelectionList *list, Vis_SelectionFilter *filter) {
    for (int i = 0; i < pBspRenderer->num_faces; ++i) {
        int pFaceID = pBspRenderer->faces[i].uFaceID;
        BLVFace *pFace = &pIndoor->faces[pFaceID];
        if (isFacePartOfSelection(pFace, filter)) {
            Vis_ObjectInfo *v8 = DetermineFacetIntersection(pFace, Pid(OBJECT_Face, pFaceID), pick_depth);
            if (v8)
                list->AddObject(v8->object_type, v8->depth, v8->object_pid);
        }
    }
}

void Vis::PickOutdoorFaces_Keyboard(float pick_depth, Vis_SelectionList *list,
                                    Vis_SelectionFilter *filter) {
    for (BSPModel &model : pOutdoor->pBModels) {
        bool reachable;
        if (IsBModelVisible(&model, pick_depth, &reachable)) {
            if (reachable) {
                for (int faceId : model.faces) {
                    BLVFace &face = pOutdoor->faces[faceId];
                    if (isFacePartOfSelection(&face, filter)) {
                        Pid pid = Pid::face(face.faceId);
                        if (Vis_ObjectInfo *object_info = DetermineFacetIntersection(&face, pid, pick_depth))
                            list->AddObject(object_info->object_type, object_info->depth, object_info->object_pid);
                    }
                }
            }
        }
    }
}
