#include "MapBook.h"

#include <bit>
#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Engine.h"

#include "GUI/UI/UIGame.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/Math/TrigLut.h"

void DrawBook_Map_sub(int tl_x, int tl_y, int br_x, int br_y);


static constexpr Recti MAP_RECT(89, 41, 264, 264); // The map on the pages.

GUIWindow_MapBook::GUIWindow_MapBook() :
    GUIWindow_Book(WINDOW_MAPS_BOOK, assets->getIcon("sbmap"), game_ui_tome_maps, {546, 353}) {
    viewparams->sViewCenterX = pParty->pos.x;
    viewparams->sViewCenterY = pParty->pos.y;
    viewparams->ClampMapViewPosition();

    ui_book_button1_on = assets->getIcon("zoom-on");
    ui_book_button2_on = assets->getIcon("zoot-on");
    ui_book_button3_on = assets->getIcon("tabNon");
    ui_book_button4_on = assets->getIcon("tabSon");
    ui_book_button5_on = assets->getIcon("tabEon");
    ui_book_button6_on = assets->getIcon("tabWon");
    ui_book_button1_off = assets->getIcon("zoom-off");
    ui_book_button2_off = assets->getIcon("zoot-off");
    ui_book_button3_off = assets->getIcon("tabNoff");
    ui_book_button4_off = assets->getIcon("tabSoff");
    ui_book_button5_off = assets->getIcon("tabEoff");
    ui_book_button6_off = assets->getIcon("tabWoff");

    _zoomIn = &addTab({398, 1}, {50, 34}, BOOK_ZOOM_IN, INPUT_ACTION_ZOOM_IN, localization->str(LSTR_ZOOM_IN),
                      ui_book_button1_on, {398, 1}, ui_book_button1_off, {408, 2});
    _zoomOut = &addTab({398, 38}, {50, 34}, BOOK_ZOOM_OUT, INPUT_ACTION_ZOOM_OUT, localization->str(LSTR_ZOOM_OUT),
                       ui_book_button2_on, {398, 38}, ui_book_button2_off, {408, 38});
    _up = &addTab({397, 113}, {50, 34}, BOOK_SCROLL_UP, INPUT_ACTION_DIALOG_UP, localization->str(LSTR_SCROLL_UP),
                  ui_book_button3_on, {398, 113}, ui_book_button3_off, {408, 113});
    _down = &addTab({397, 150}, {50, 34}, BOOK_SCROLL_DOWN, INPUT_ACTION_DIALOG_DOWN, localization->str(LSTR_SCROLL_DOWN),
                    ui_book_button4_on, {399, 150}, ui_book_button4_off, {408, 150});
    _right = &addTab({397, 188}, {50, 34}, BOOK_SCROLL_RIGHT, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_RIGHT),
                     ui_book_button5_on, {397, 188}, ui_book_button5_off, {408, 188});
    _left = &addTab({397, 226}, {50, 34}, BOOK_SCROLL_LEFT, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_LEFT),
                    ui_book_button6_on, {397, 226}, ui_book_button6_off, {408, 226});
    _zoomIn->setId("MapBook_ZoomIn");
    _zoomOut->setId("MapBook_ZoomOut");
    _up->setId("MapBook_Up");
    _down->setId("MapBook_Down");
    _right->setId("MapBook_Right");
    _left->setId("MapBook_Left");

    _frame.setImage(ui_book_map_frame);
    view().addChild(&_frame, {67, 14});
    _map.box().setMinSize(MAP_RECT.size());
    _map.box().setMaxSize(MAP_RECT.size());
    view().addChild(&_map, MAP_RECT.topLeft());

    // The map's name and the party's coordinates are centered on the map.
    _coordinates.setFont(assets->pFontComic.get());
    _coordinates.setAlignment(LABEL_ALIGN_CENTER);
    _coordinates.setFixedWidth(MAP_RECT.w);
    _coordinates.setColor(ui_book_map_coordinates_color);
    view().addChild(&_coordinates, {MAP_RECT.x, 320});
}

void GUIWindow_MapBook::Update() {
    auto [minX, maxX] = viewparams->GetMapViewMinMaxX();
    auto [minY, maxY] = viewparams->GetMapViewMinMaxY();

    std::optional<BookButtonAction> action = takeAction();
    if (action == BOOK_ZOOM_IN && viewparams->uMapBookMapZoom / 128 < 12) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->CenterOnPartyZoomIn();
    } else if (action == BOOK_ZOOM_OUT && viewparams->uMapBookMapZoom / 128 > 3) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->CenterOnPartyZoomOut();
    } else if (action == BOOK_SCROLL_UP && viewparams->sViewCenterY < maxY) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->MapViewUp();
    } else if (action == BOOK_SCROLL_DOWN && viewparams->sViewCenterY > minY) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->MapViewDown();
    } else if (action == BOOK_SCROLL_RIGHT && viewparams->sViewCenterX < maxX) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->MapViewRight();
    } else if (action == BOOK_SCROLL_LEFT && viewparams->sViewCenterX > minX) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->MapViewLeft();
    }

    auto [newMinX, newMaxX] = viewparams->GetMapViewMinMaxX(); // The action can change the range.
    auto [newMinY, newMaxY] = viewparams->GetMapViewMinMaxY();
    _zoomIn->setChecked(!(viewparams->uMapBookMapZoom / 128 < 12));
    _zoomOut->setChecked(!(viewparams->uMapBookMapZoom / 128 > 3));
    _up->setChecked(!(viewparams->sViewCenterY < newMaxY));
    _down->setChecked(!(viewparams->sViewCenterY > newMinY));
    _right->setChecked(!(viewparams->sViewCenterX < newMaxX));
    _left->setChecked(!(viewparams->sViewCenterX > newMinX));

    if (engine->_currentLoadedMapId != MAP_INVALID)
        setTitle(pMapTable->pInfos[engine->_currentLoadedMapId].name, ui_book_map_title_color, Recti(MAP_RECT.x, 12, MAP_RECT.w, 0));
    _coordinates.setText(localization->format(LSTR_X_D_Y_D, static_cast<int>(pParty->pos.x), static_cast<int>(pParty->pos.y)));

    GUIWindow_Book::Update();
}

std::string GUIWindow_MapBook::hintUnderMouse() {
    if (!view().rect().contains(mouse->position()))
        return {};
    return _map.hintAt(mouse->position() - _map.rect().topLeft());
}

BookMapView::BookMapView() {
    setMouseTransparent(true);
}

void BookMapView::paint() {
    Recti rect = this->rect();
    DrawBook_Map_sub(rect.x, rect.y, rect.x + rect.w, rect.y + rect.h);
    render->ResetUIClipRect();
}

//----- (00442955) --------------------------------------------------------
void DrawBook_Map_sub(int tl_x, int tl_y, int br_x, int br_y) {
    // TODO(captainurist): this needs to be merged with GameUI_DrawMinimap

    Vec2i screenCenter((tl_x + br_x) / 2, (tl_y + br_y) / 2);

    render->SetUIClipRect(Recti(tl_x, tl_y, br_x - tl_x, br_y - tl_y));

    Vec2f center(viewparams->sViewCenterX, viewparams->sViewCenterY);

    if (viewparams->uMapBookMapZoom == 384)
        center = Vec2f(viewparams->indoor_center_x, viewparams->indoor_center_y);

    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR) {  // outdoors
        int screenWidth = br_x - tl_x + 1;
        int screenHeight = br_y - tl_y + 1;

        int loc_power = std::countr_zero(static_cast<unsigned int>(viewparams->location_minimap->width()));
        int scale_increment = (1 << (loc_power + 16)) / viewparams->uMapBookMapZoom;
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
        render->DrawQuad2D(minimaptemp, {tl_x, tl_y});
    } else {  // indoors
        if (!pIndoor->mapOutlines.empty()) {
            render->BeginLines2D();
            for (unsigned i = 0; i < pIndoor->mapOutlines.size(); ++i) {
                BLVMapOutline *pOutline = &pIndoor->mapOutlines[i];

                if (pIndoor->faces[pOutline->uFace1ID].Visible() &&
                    pIndoor->faces[pOutline->uFace2ID].Visible()) {
                    if (pIndoor->faces[pOutline->uFace1ID].attributes & FACE_SeenByParty ||
                        pIndoor->faces[pOutline->uFace2ID].attributes & FACE_SeenByParty) {
                        pOutline->uFlags = pOutline->uFlags | 1;
                        pIndoor->_visible_outlines[i >> 3] |= 1 << (7 - i % 8);

                        Vec2f Vert1 = (pIndoor->vertices[pOutline->uVertex1ID].xy() - center) / 65536.0f;
                        Vec2f Vert2 = (pIndoor->vertices[pOutline->uVertex2ID].xy() - center) / 65536.0f;

                        Vert1.y = -Vert1.y;
                        Vert2.y = -Vert2.y;

                        Vec2i linea = screenCenter + (Vert1 * viewparams->uMapBookMapZoom).toInt();
                        Vec2i lineb = screenCenter + (Vert2 * viewparams->uMapBookMapZoom).toInt();

                        render->RasterLine2D(linea, lineb, colorTable.Black);
                    }
                }
            }
            render->EndLines2D();
        }
    }

    // Direction arrow drawing
    int ArrowXPos = (pParty->pos.x - center.x) * viewparams->uMapBookMapZoom / 65536.0f + screenCenter.x - 3;
    int ArrowYPos = screenCenter.y - ((pParty->pos.y - center.y) * viewparams->uMapBookMapZoom / 65536.0f) - 3;
    bool DrawArrow = 1;

    if (ArrowXPos >= (signed int)tl_x) {
        if (ArrowXPos > (signed int)br_x) {
            if ((signed int)(ArrowXPos - 3) > (signed int)br_x) DrawArrow = 0;
            ArrowXPos = br_x;
        }
    } else {
        if ((signed int)(ArrowXPos + 3) < (signed int)tl_x) DrawArrow = 0;
        ArrowXPos = tl_x;
    }

    if (ArrowYPos >= (signed int)tl_y) {
        if (ArrowYPos > br_y) {
            if ((ArrowYPos - 3) > br_y) DrawArrow = 0;
            ArrowYPos = br_y;
        }
    } else {
        if ((ArrowYPos + 3) < (signed int)tl_y) DrawArrow = 0;
        ArrowYPos = tl_y;
    }

    if (DrawArrow == 1) {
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

        render->DrawQuad2D(game_ui_minimap_dirs[ArrowOctant], {ArrowXPos, ArrowYPos}, colorTable.Red);
    }

    if (!pLevelDecorations.empty()) {
        render->BeginLines2D();
        for (unsigned i = 0; i < (signed int)pLevelDecorations.size(); ++i) {
            if (pLevelDecorations[i].uFlags & LEVEL_DECORATION_VISIBLE_ON_MAP) {
                Vec2f decPos = (pLevelDecorations[i].vPosition.xy() - center) / 65536.0f;
                decPos.y = -decPos.y;

                Vec2i screenPos = screenCenter + (decPos * viewparams->uMapBookMapZoom).toInt();

                if (viewparams->uMapBookMapZoom > 512) {
                    render->RasterLine2D(screenPos + Pointi(-1, -1), screenPos + Pointi(-1, 1), colorTable.White);
                    render->RasterLine2D(screenPos + Pointi(0, -1), screenPos + Pointi(0, 1), colorTable.White);
                    render->RasterLine2D(screenPos + Pointi(1, -1), screenPos + Pointi(1, 1), colorTable.White);
                } else {
                    render->RasterLine2D(screenPos, screenPos, colorTable.White);
                }
            }
        }
        render->EndLines2D();
    }
}

std::string BookMapView::hintAt(Pointi point) const {
    int v20 = viewparams->sViewCenterX;
    int v21 = viewparams->sViewCenterY;
    if (viewparams->uMapBookMapZoom == 384) {
        v20 = viewparams->indoor_center_x;
        v21 = viewparams->indoor_center_y;
    }

    Pointi center(rect().w / 2, rect().h / 2);
    double v0 = 1.0 / (float)((signed int)viewparams->uMapBookMapZoom * 0.000015258789);

    int global_coord_X = (int64_t)((double)(point.x - center.x) * v0 + (double)v20);
    int global_coord_Y = (int64_t)((double)v21 - (double)(point.y - center.y) * v0);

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
