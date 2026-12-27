#include "MapBookWidget.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Party.h"

#include "GUI/GUIFont.h"

#include "Library/Color/ColorTable.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"

#include "Utility/Math/TrigLut.h"

#include "InterfaceArt.h"
#include "TextPopup.h"

static Vec2f mapBookWorldCenter() {
    if (viewparams->uMapBookMapZoom == 384)
        return Vec2f(viewparams->indoor_center_x, viewparams->indoor_center_y);
    return Vec2f(viewparams->sViewCenterX, viewparams->sViewCenterY);
}

/**
 * Draws the map in the map book. Shows the part that the player zoomed and scrolled to, see `viewparams`.
 *
 * @param tl_x                          Left edge of the map, in window pixels.
 * @param tl_y                          Top edge of the map.
 * @param br_x                          Right edge of the map.
 * @param br_y                          Bottom edge of the map.
 * @param scale                         Window pixels per art pixel.
 * @offset 0x442955
 */
static void DrawBook_Map_sub(int tl_x, int tl_y, int br_x, int br_y, float scale) {
    // TODO(captainurist): this needs to be merged with `drawMinimap()` in `MinimapWidget.cpp`.

    Vec2i screenCenter((tl_x + br_x) / 2, (tl_y + br_y) / 2);

    int zoom = std::lround(viewparams->uMapBookMapZoom * scale); // In window pixels.

    Vec2f center = mapBookWorldCenter();

    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR) { // outdoors
        int screenWidth = br_x - tl_x + 1;
        int screenHeight = br_y - tl_y + 1;

        int loc_power = std::countr_zero(static_cast<unsigned int>(viewparams->location_minimap->width()));
        int scale_increment = (1 << (loc_power + 16)) / zoom;
        double MapSizeScale = (double)(1 << (16 - loc_power));
        int stepX_r_resets =
            (unsigned int)(int64_t)
            ((double)(center.x - maxPartyAxisDistance / (viewparams->uMapBookMapZoom / 384) + 32768) / MapSizeScale) << 16;
        int stepY_r = (int)(int64_t)
            ((double)(-center.y - maxPartyAxisDistance / (viewparams->uMapBookMapZoom / 384) + 32768) / MapSizeScale) << 16;
        int scaled_posY = stepY_r >> 16;

        // TODO(captainurist): function-local static that owns a texture, make it a member.
        static std::unique_ptr<GraphicsImage> minimaptemp;

        RgbaImage minimapImage = RgbaImage::solid(Color(), screenWidth, screenHeight);
        Color *minitempix = minimapImage.pixels().data();
        const Color *minimap_pixels = viewparams->location_minimap->rgba().pixels().data();
        int textr_width = viewparams->location_minimap->width();

        // nearest neiborhood scaling
        // if (texture8_data)
        // TODO(pskelton): stretch texture dont scale it
        {
            for (unsigned i = 0; i < screenHeight; ++i) {
                int map_tile_Y = (scaled_posY - 80) / 4;
                int stepX_r = stepX_r_resets;
                for (unsigned j = 0; j < screenWidth; ++j) {
                    int scaled_posX = stepX_r >> 16;
                    int map_tile_X = (scaled_posX - 80) / 4;
                    if (!pOutdoor->IsMapCellFullyRevealed(map_tile_X, map_tile_Y)) {
                        if (pOutdoor->IsMapCellPartiallyRevealed(map_tile_X,
                            map_tile_Y)) {
                            if (!((i + screenCenter.x + j) % 2)) {
                                minitempix[j + i * screenWidth] = colorTable.GrayBlack;
                            } else {
                                minitempix[j + i * screenWidth] = minimap_pixels[scaled_posX + scaled_posY * textr_width];
                            }
                        } else {
                            minitempix[j + i * screenWidth] = colorTable.Black;
                        }
                    } else {
                        minitempix[j + i * screenWidth] = minimap_pixels[scaled_posX + scaled_posY * textr_width];
                    }
                    stepX_r += scale_increment;
                }
                stepY_r += scale_increment;
                scaled_posY = stepY_r >> 16;
            }
        }

        minimaptemp = GraphicsImage::Create(std::move(minimapImage));
        render->DrawQuad2D(minimaptemp, Recti(Pointi(tl_x, tl_y), minimaptemp->size()));
    } else { // indoors
        if (!pIndoor->mapOutlines.empty()) {
            render->BeginLines2D();
            for (unsigned i = 0; i < pIndoor->mapOutlines.size(); ++i) {
                BLVMapOutline *pOutline = &pIndoor->mapOutlines[i];

                if (pIndoor->faces[pOutline->uFace1ID].Visible() &&
                    pIndoor->faces[pOutline->uFace2ID].Visible()) {
                    if (pIndoor->faces[pOutline->uFace1ID].attributes & FACE_SeenByParty ||
                        pIndoor->faces[pOutline->uFace2ID].attributes & FACE_SeenByParty) {
                        Vec2f Vert1 = (pIndoor->vertices[pOutline->uVertex1ID].xy() - center) / 65536.0f;
                        Vec2f Vert2 = (pIndoor->vertices[pOutline->uVertex2ID].xy() - center) / 65536.0f;

                        Vert1.y = -Vert1.y;
                        Vert2.y = -Vert2.y;

                        Vec2i linea = screenCenter + (Vert1 * zoom).toInt();
                        Vec2i lineb = screenCenter + (Vert2 * zoom).toInt();

                        render->RasterLine2D(linea, lineb, colorTable.Black, std::max(1, static_cast<int>(scale)));
                    }
                }
            }
            render->EndLines2D();
        }
    }

    auto artAt = [&](const Vec3f &pos) {
        Vec2f offset = (pos.xy() - center) * (zoom / 65536.0f);
        return ArtScale{screenCenter + Vec2f(offset.x, -offset.y).toInt(), scale};
    };

    // Direction arrow drawing. An arrow that reaches past an edge of the map by up to 3 art pixels is moved in.
    ArtScale partyArt = artAt(pParty->pos);
    Recti arrow = partyArt.rect({-3, -3}, game_ui_minimap_dirs[0]->size());
    int slack = partyArt.edge(3);
    if (arrow.x >= tl_x - slack && arrow.x <= br_x + slack && arrow.y >= tl_y - slack && arrow.y <= br_y + slack) {
        arrow.x = std::clamp(arrow.x, tl_x, br_x);
        arrow.y = std::clamp(arrow.y, tl_y, br_y);
        int ArrowOctant = 0;
        int PartyDirection = pParty->_viewYaw & TrigLUT.uDoublePiMask;
        if (PartyDirection <= 1920) ArrowOctant = 6;
        if (PartyDirection < 1664) ArrowOctant = 5;
        if (PartyDirection <= 1408) ArrowOctant = 4;
        if (PartyDirection < 1152) ArrowOctant = 3;
        if (PartyDirection <= 896) ArrowOctant = 2;
        if (PartyDirection < 640) ArrowOctant = 1;
        if (PartyDirection <= 384) ArrowOctant = 0;
        if (PartyDirection < 128 || PartyDirection > 1920) ArrowOctant = 7;

        render->DrawQuad2D(game_ui_minimap_dirs[ArrowOctant], arrow, colorTable.Red);
    }

    for (const LevelDecoration &decoration : pLevelDecorations) {
        if (decoration.uFlags & LEVEL_DECORATION_VISIBLE_ON_MAP) {
            Recti dot = viewparams->uMapBookMapZoom > 512 ? Recti(-1, -1, 3, 3) : Recti(0, 0, 1, 1);
            render->FillRect(artAt(decoration.vPosition).rect(dot), colorTable.White);
        }
    }
}

std::optional<PopupSubject> MapBookWidget::popupSubjectAt(Pointi point) {
    std::string hint = hintAt(point);
    if (hint.empty())
        return std::nullopt;
    int width = assets->pFontArrus->GetLineWidth(hint) + 32;
    return hintSubject(std::move(hint), width, POPUP_AT_MOUSE);
}

void MapBookWidget::paint(Renderer *renderer) {
    Recti rect = this->rect();
    renderer->pushClipRect(rect);
    DrawBook_Map_sub(rect.x, rect.y, rect.x + rect.w, rect.y + rect.h, art().factor);
    renderer->popClipRect();
}

std::string MapBookWidget::hintAt(Pointi point) const {
    Vec2f worldCenter = mapBookWorldCenter();

    Pointi offset = ArtScale{rect().center(), art().factor}.toArt(point);
    double v0 = 1.0 / (float)((signed int)viewparams->uMapBookMapZoom * 0.000015258789);

    int global_coord_X = (int64_t)((double)offset.x * v0 + (double)worldCenter.x);
    int global_coord_Y = (int64_t)((double)worldCenter.y - (double)offset.y * v0);

    std::string result;

    int map_tile_X = std::abs(global_coord_X + maxPartyAxisDistance) / 512;
    int map_tile_Y = std::abs(global_coord_Y - maxPartyAxisDistance) / 512;
    if (pOutdoor->IsMapCellFullyRevealed(map_tile_X, map_tile_Y) &&
        uCurrentlyLoadedLevelType == LEVEL_OUTDOOR &&
        !pOutdoor->pBModels.empty()) {
        for (BSPModel &model : pOutdoor->pBModels) {
            if (Vec2i((int)model.boundingCenter.x - global_coord_X,
                      (int)model.boundingCenter.y - global_coord_Y).length() < model.boundingRadius) {
                for (int faceId : model.faces) {
                    BLVFace &face = pOutdoor->faces[faceId];
                    if (face.eventId) {
                        if (!(face.attributes & FACE_EVENT_IS_HINT)) {
                            std::string hintString = getEventHintString(face.eventId);
                            if (!hintString.empty())
                                result = hintString;
                        }
                    }
                }
            }
        }
    }

    return result;
}
