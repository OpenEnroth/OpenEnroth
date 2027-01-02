#pragma once

#include "Library/Geometry/Vec.h"
#include "Library/Geometry/Plane.h"

struct BLVFace;
struct RenderVertexSoft;

/**
 * @offset 0x49C5DA
 */
bool CalcPortalShapePoly(const BLVFace *pFace, RenderVertexSoft *pVertices,
                         unsigned int *pNumVertices, Planef *pOutFrustum);

/**
 * @offset 0x49C720
 */
bool CalcPortalFrustum(RenderVertexSoft *pFaceBounding, Planef *pPortalDataFrustum);

/**
 * @offset 0x49C7C5
 */
bool CalcPortalFrustumPlane(RenderVertexSoft *pFaceBounding1,
                            RenderVertexSoft *pFaceBounding2,
                            Vec3f *pRayStart,
                            Planef *pPortalDataFrustum);

/**
 * @offset 0x49C9E3
 */
bool CalcFaceBounding(const BLVFace *pFace,
                      RenderVertexSoft *pFaceLimits,
                      unsigned int uNumVertices,
                      RenderVertexSoft *pOutBounding);

/**
 * @offset 0x49D379
 */
void CalcPolygonLimits(const BLVFace *pFace,
                       RenderVertexSoft pOutVertices[4]);

/**
 * @offset 0x49CE9E
 */
void _49CE9E(const BLVFace *pFace, RenderVertexSoft *pVertices,
             unsigned int uNumVertices, RenderVertexSoft *pOutLimits);
