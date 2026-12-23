#pragma once

#include <cstdint>
#include <memory>

#include "Library/Color/Color.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

class GraphicsImage;

/**
 * Rectangle of the 3D view in the vanilla interface, in interface units.
 */
inline constexpr Recti LEGACY_VIEWPORT = {8, 8, 461, 345};

/**
 * Opening of the vanilla frame around the 3D view, `LEGACY_VIEWPORT` without its last row and column.
 */
inline constexpr Sizei VIEW_OPENING_SIZE = {460, 344};

/**
 * Rectangle of the 3D view in interface units, which `GameViewport` keeps up to date.
 */
extern Recti pViewport;

struct ViewingParams {
    inline ViewingParams() {
        draw_sw_outlines = false;
        draw_d3d_outlines = false;
    }

    void CenterOnPartyZoomIn();
    void InitGrayPalette();
    void MapViewUp();
    void MapViewLeft();
    void MapViewDown();
    void MapViewRight();
    void CenterOnPartyZoomOut();
    void ClampMapViewPosition();
    Sizei GetMapViewMinMaxOffset();
    Sizei GetMapViewMinMaxX();
    Sizei GetMapViewMinMaxY();
    void _443365(); // Sets indoor_center and minimap zoom based on level type.

    unsigned int uMinimapZoom = 0;
    unsigned int uMapBookMapZoom = 0;
    int sViewCenterX = 0;
    int sViewCenterY = 0;
    int16_t indoor_center_x = 0;
    int16_t indoor_center_y = 0;
    std::shared_ptr<GraphicsImage> location_minimap;  // unsigned int uTextureID_LocationMap; ::40
    int draw_sw_outlines = 0;
    int draw_d3d_outlines = 0;
    Color pPalette[256] {};
};

extern std::unique_ptr<ViewingParams> viewparams;
