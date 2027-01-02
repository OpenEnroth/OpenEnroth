#pragma once

#include <cstdint>
#include <memory>

#include "Library/Color/Color.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"
#include "Library/Image/Palette.h"

class GraphicsImage;

extern Recti pViewport;

struct ViewingParams {
    inline ViewingParams() {
        draw_sw_outlines = false;
        draw_d3d_outlines = false;
    }

    /**
     * @offset 0x443291
     */
    void CenterOnPartyZoomIn();

    /**
     * @offset 0x443343
     */
    void InitGrayPalette();

    /**
     * @offset 0x443219
     */
    void MapViewUp();

    /**
     * @offset 0x443225
     */
    void MapViewLeft();

    /**
     * @offset 0x443231
     */
    void MapViewDown();

    /**
     * @offset 0x44323D
     */
    void MapViewRight();

    /**
     * @offset 0x443249
     */
    void CenterOnPartyZoomOut();

    /**
     * @offset 0x4432E7
     */
    void ClampMapViewPosition();
    Sizei GetMapViewMinMaxOffset();
    Sizei GetMapViewMinMaxX();
    Sizei GetMapViewMinMaxY();

    /**
     * @offset 0x443365
     */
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
