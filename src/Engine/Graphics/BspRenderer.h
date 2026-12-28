#pragma once

#include <algorithm>
#include <array>
#include <vector>

#include "Engine/Graphics/Camera.h"

#include "Library/Geometry/Plane.h"

struct BspRenderer;

struct BspRenderer_ViewportNode {
    int uSectorID = 0; // sector that this node shows
    int uFaceID = 0; // face id of the portal through which we're seeing this node
    int parentNodeId = 0;
    std::array<Planef, FRUSTUM_PLANE_COUNT> ViewportNodeFrustum = {{}}; // frustum planes of portal

 private:
    void SetFrustumToCamera();

    friend BspRenderer;
};

struct BspFace {
    int uFaceID = 0;
    int uNodeID = 0;
};

struct BspRenderer {
 public:
    void Clear();
    void Render();

    /**
     * @param sectorId                  Sector of an indoor location.
     * @return                          Whether the camera is in the sector or sees it through a portal. Sectors past
     *                                  the `MaxVisibleSectors` limit don't count.
     */
    [[nodiscard]] bool isSectorVisible(int sectorId) const {
        return std::ranges::contains(visibleSectorIds, sectorId);
    }

    // TODO(yoctozepto): hide these
    unsigned int num_faces = 0;
    std::array<BspFace, 1500> faces = { {} };

    unsigned int num_nodes = 0;
    std::array<BspRenderer_ViewportNode, 150> nodes = { {} };

    std::vector<int> visibleSectorIds; // The camera's sector first, at most `MaxVisibleSectors` of them.

 private:
    void AddFace(const int node_id, const int uFaceID);
    void AddNode();
    void AddBSPFaces(const int node_id, const int bspNodeId);
};

extern BspRenderer *pBspRenderer;
