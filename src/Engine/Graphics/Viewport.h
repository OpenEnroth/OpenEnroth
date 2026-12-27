#pragma once

#include <cstdint>
#include <memory>

#include "Library/Color/Color.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"
#include "Library/Image/Palette.h"

class GraphicsImage;

/**
 * Size of vanilla's screen in art pixels, the smallest window that a screen has to fit at a scale of 1.
 */
inline constexpr Sizei LEGACY_SCREEN_SIZE = {640, 480};

/**
 * Rectangle of the 3D view on vanilla's screen.
 */
inline constexpr Recti LEGACY_VIEWPORT = {8, 8, 461, 345};

/**
 * Opening of the vanilla frame around the 3D view, `LEGACY_VIEWPORT` without its last row and column.
 */
inline constexpr Sizei VIEW_OPENING_SIZE = {460, 344};

/**
 * Rectangle of the 3D view in window pixels, which `ViewportWidget` keeps up to date.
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
    std::shared_ptr<GraphicsImage> location_minimap; // unsigned int uTextureID_LocationMap;
    int draw_sw_outlines = 0;
    int draw_d3d_outlines = 0;
    Palette pPalette;
};

extern std::unique_ptr<ViewingParams> viewparams;
