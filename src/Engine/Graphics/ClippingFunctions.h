#pragma once

#include "Engine/Graphics/RenderEntities.h"

#include "Library/Geometry/Plane.h"
#include "Library/Geometry/Vec.h"

struct VertexBuffer {
    std::array<RenderVertexSoft, 64> pVertices = {{}};
    int uNumVertices = 0;
};

struct ClippingFunctions {
    /**
     * @offset 0x4980B9
     */
    static bool ClipVertsToFace(RenderVertexSoft *a1, unsigned int uNumVertices, float a3, float a4, float a5,
                                RenderVertexSoft *pOutVertices, signed int *pOutNumVertices);

    /**
     * @offset 0x498377
     */
    static bool ClipVertsToPortal(RenderVertexSoft *pPortalBounding, unsigned int uNumVertices, Planef *pVertices,
                                  RenderVertexSoft *pVertices2, unsigned int *pOutNumVertices);

    static bool ClipVertsToFrustumPlane(RenderVertexSoft *pInVertices, signed int pInNumVertices, RenderVertexSoft *pOutVertices,
                                        unsigned int *pOutNumVertices, const Vec3f *CamFrustumNormal, float CamDotDistance, bool *VertsAdjusted);

    /**
     * @offset 0x498737
     */
    static void AddVertex(VertexBuffer *pVertexBuffer, RenderVertexSoft *pVertex);

    /**
     * @offset 0x498774
     */
    static bool AdjustVertToClipEdge(RenderVertexSoft *a1, RenderVertexSoft *a2, RenderVertexSoft *a3, Vec3f *a4, RenderVertexSoft *a5);

    /**
     * @offset 0x49895A
     */
    static bool AreVectorsCollinear(RenderVertexSoft *a1, RenderVertexSoft *a2, Vec3f *a3);

    /**
     * @offset 0x4989E1
     */
    static bool DoDecalVertsNeedClipping(RenderVertexSoft *a1, RenderVertexSoft *a2, RenderVertexSoft *a3, Vec3f *a4);
};
