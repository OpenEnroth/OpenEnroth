#include "MinimapWidget.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/BSPModel.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/ObjectTable.h"

#include "Library/Color/ColorTable.h"

#include "Utility/Math/TrigLut.h"

#include "InterfaceArt.h"
#include "TextPopup.h"

static constexpr Color ui_game_minimap_outline_color = colorTable.Blue;
static constexpr Color ui_game_minimap_actor_friendly_color = colorTable.Green;
static constexpr Color ui_game_minimap_actor_hostile_color = colorTable.Red;
static constexpr Color ui_game_minimap_actor_corpse_color = colorTable.Yellow;
static constexpr Color ui_game_minimap_decoration_color_1 = colorTable.White;
static constexpr Color ui_game_minimap_projectile_color = colorTable.Red;
static constexpr Color ui_game_minimap_treasure_color = colorTable.Blue;

/**
 * Draws a dot of the map.
 *
 * @param art                           Where the dot goes, with its middle at the origin.
 * @param shape                         Rectangles that make up the dot, from its middle.
 * @param color                         Color of the dot.
 */
static void drawDot(const ArtScale &art, std::initializer_list<Recti> shape, Color color) {
    for (const Recti &rect : shape)
        render->FillRect(art.rect(rect), color);
}

/**
 * Draws the map, its lines and the party's arrow. The compass and the frame are drawn separately.
 *
 * @param rect                          Rectangle of the window to draw the minimap at, 137x117 in the vanilla layout.
 * @param scale                         Window pixels that a pixel of vanilla's art takes.
 * @param artZoom                       The number of vanilla's pixels a location map should take. Default outdoor zoom
 *                                      level is 512, so that means that an outdoor location map would take 512x512
 *                                      pixels on screen if not cropped. For indoor locations, this is the number of
 *                                      pixels an indoor location the size of a regular outdoor location would take.
 *                                      Note that outdoor location size is 2^16x2^16 in in-game coordinates.
 * @offset 0x441D38
 */
static void drawMinimap(const Recti &rect, float scale, int artZoom) {
    int zoom = std::lround(artZoom * scale); // In window pixels.
    int lineWidth = std::max(1, static_cast<int>(scale));
    Pointi center = rect.center();
    render->SetUIClipRect(rect);

    bool bWizardEyeActive = pParty->wizardEyeActive();
    Mastery uWizardEyeSkillLevel = pParty->wizardEyeSkillLevel();
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_CARTOGRAPHER)) {
        bWizardEyeActive = true;
        uWizardEyeSkillLevel = uWizardEyeSkillLevel > MASTERY_EXPERT ? uWizardEyeSkillLevel : MASTERY_EXPERT;
    }

    if (engine->config->debug.WizardEye.value()) {
        bWizardEyeActive = true;
        uWizardEyeSkillLevel = MASTERY_MASTER;
    }

    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        // TODO(captainurist): function-local static that owns a texture, make it a member.
        static std::unique_ptr<GraphicsImage> minimaptemp;

        int imageWidth = viewparams->location_minimap->width(); // Assume a square image.

        // Party position in fixpoint image coordinates.
        // Map is 2^16 by 2^16 in in-game coords, but (0, 0) is in the center of the map.
        int partyx16 = static_cast<int>(pParty->pos.x + 32768) * imageWidth;
        int partyy16 = static_cast<int>(32768 - pParty->pos.y) * imageWidth;

        // Top-left corner position in fixpoint image coordinates.
        int startx16 = partyx16 - (rect.w << 16) / (2 * zoom) * imageWidth;
        int starty16 = partyy16 - (rect.h << 16) / (2 * zoom) * imageWidth;

        // TODO(pskelton): could stretch texture rather than rescale
        RgbaImage minimapImage = RgbaImage::solid(Color(), rect.size());
        const RgbaImage &source = viewparams->location_minimap->rgba();
        int step16 = (1 << 16) * imageWidth / zoom;
        for (int dstY = 0, srcY16 = starty16; dstY < rect.h; ++dstY, srcY16 += step16) {
            std::span<Color> dstLine = minimapImage[dstY];
            // A map taller than vanilla's reaches past the edge of the image near the map's edge, where the edge
            // row is repeated.
            std::span<const Color> srcLine = source[std::clamp(srcY16 >> 16, 0, source.height() - 1)];
            for (int dstX = 0, srcX16 = startx16; dstX < rect.w; ++dstX, srcX16 += step16)
                dstLine[dstX] = srcLine[std::clamp(srcX16 >> 16, 0, source.width() - 1)];
        }

        // draw image
        minimaptemp = GraphicsImage::Create(std::move(minimapImage));
        render->DrawQuad2D(minimaptemp, rect);
    } else if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        render->FillRect(rect, colorTable.NavyBlue);
        uNumBlueFacesInBLVMinimap = 0;
        render->BeginLines2D();
        for (unsigned i = 0; i < (unsigned)pIndoor->mapOutlines.size(); ++i) {
            BLVMapOutline *pOutline = &pIndoor->mapOutlines[i];

            if (pIndoor->faces[pOutline->uFace1ID].Visible() &&
                pIndoor->faces[pOutline->uFace2ID].Visible()) {
                if (pOutline->uFlags & 1) {
                    // Outdoor map size is 65536 x 65536, so we're normalizing the coords the same way it's done for
                    // outdoor maps.
                    Vec2f Vert1 = (pIndoor->vertices[pIndoor->mapOutlines[i].uVertex1ID] - pParty->pos).xy() / 65536.0f;
                    Vec2f Vert2 = (pIndoor->vertices[pIndoor->mapOutlines[i].uVertex2ID] - pParty->pos).xy() / 65536.0f;

                    // In-game VS screen-space Y are flipped.
                    Vert1.y = -Vert1.y;
                    Vert2.y = -Vert2.y;

                    Vec2i linea = center + (zoom * Vert1).toInt();
                    Vec2i lineb = center + (zoom * Vert2).toInt();

                    if (bWizardEyeActive && uWizardEyeSkillLevel >= MASTERY_MASTER &&
                        (pIndoor->faces[pOutline->uFace1ID].Clickable() ||
                            pIndoor->faces[pOutline->uFace2ID].Clickable()) &&
                        (pIndoor->faces[pOutline->uFace1ID].eventId ||
                            pIndoor->faces[pOutline->uFace2ID].eventId)) {
                        if (uNumBlueFacesInBLVMinimap < 49) {
                            pBlueFacesInBLVMinimapIDs[uNumBlueFacesInBLVMinimap++] = i;
                            continue;
                        }
                    }

                    int LineGreyDim = std::abs(pOutline->sZ - pParty->pos.z) / 8;
                    if (LineGreyDim > 100) LineGreyDim = 100;
                    render->RasterLine2D(linea, lineb, viewparams->pPalette[-LineGreyDim + 200], lineWidth);
                }
            }
        }

        for (unsigned i = 0; i < uNumBlueFacesInBLVMinimap; ++i) {
            BLVMapOutline *pOutline = &pIndoor->mapOutlines[pBlueFacesInBLVMinimapIDs[i]];
            int pX = center.x + zoom * (pIndoor->vertices[pOutline->uVertex1ID].x - pParty->pos.x) / 65536.0f;
            int pY = center.y - zoom * (pIndoor->vertices[pOutline->uVertex1ID].y - pParty->pos.y) / 65536.0f;
            int pZ = center.x + zoom * (pIndoor->vertices[pOutline->uVertex2ID].x - pParty->pos.x) / 65536.0f;
            int pW = center.y - zoom * (pIndoor->vertices[pOutline->uVertex2ID].y - pParty->pos.y) / 65536.0f;
            render->RasterLine2D(Pointi(pX, pY), Pointi(pZ, pW), ui_game_minimap_outline_color, lineWidth);
        }
        render->EndLines2D();
    }

    auto artAt = [&](const Vec3f &pos) {
        return ArtScale{Pointi(center.x + (pos.x - pParty->pos.x) * zoom / 65536.0f, center.y - (pos.y - pParty->pos.y) * zoom / 65536.0f), scale};
    };

    // draw objects on the minimap
    if (bWizardEyeActive) {
        if (uWizardEyeSkillLevel >= MASTERY_EXPERT) {
            for (unsigned i = 0; i < pSpriteObjects.size(); ++i) {
                if (pSpriteObjects[i].spriteId == SPRITE_NULL || !pSpriteObjects[i].uObjectDescID)
                    continue;
                ArtScale art = artAt(pSpriteObjects[i].vPosition);
                if (pObjectTable->pObjects[pSpriteObjects[i].uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE) {
                    drawDot(art, {{0, 0, 1, 1}}, ui_game_minimap_projectile_color);
                } else if (artZoom > 512) {
                    drawDot(art, {{-2, 0, 1, 2}, {-1, -1, 1, 3}, {0, -2, 1, 4}, {1, -1, 1, 3}, {2, 0, 1, 2}}, ui_game_minimap_treasure_color);
                } else {
                    drawDot(art, {{-1, -1, 2, 2}}, ui_game_minimap_treasure_color);
                }
            }
        }
        for (const Actor &actor : pActors) {
            if (actor.aiState != Removed &&
                actor.aiState != Disabled &&
                (actor.aiState == Dead || actor.ActorNearby())) {
                Color color = ui_game_minimap_actor_friendly_color;
                if (actor.attributes & ACTOR_HOSTILE)
                    color = ui_game_minimap_actor_hostile_color;
                if (actor.aiState == Dead)
                    color = ui_game_minimap_actor_corpse_color;
                if (artZoom > 1024) {
                    drawDot(artAt(actor.pos), {{-2, -1, 1, 3}, {-1, -2, 3, 5}, {2, -1, 1, 3}}, color);
                } else {
                    drawDot(artAt(actor.pos), {{-1, -1, 2, 2}}, color);
                }
            }
        }
        for (const LevelDecoration &decoration : pLevelDecorations) {
            if (decoration.uFlags & LEVEL_DECORATION_VISIBLE_ON_MAP) {
                if (artZoom > 512) {
                    drawDot(artAt(decoration.vPosition), {{-1, -1, 3, 3}}, ui_game_minimap_decoration_color_1);
                } else {
                    drawDot(artAt(decoration.vPosition), {{0, 0, 1, 1}}, ui_game_minimap_decoration_color_1);
                }
            }
        }
    }

    // draw arrow on the minimap(include. Ritor1)
    unsigned arrow_idx;
    int rotate = pParty->_viewYaw & TrigLUT.uDoublePiMask;
    if (rotate <= 1920) arrow_idx = 6;
    if (rotate < 1664) arrow_idx = 5;
    if (rotate <= 1408) arrow_idx = 4;
    if (rotate < 1152) arrow_idx = 3;
    if (rotate <= 896) arrow_idx = 2;
    if (rotate < 640) arrow_idx = 1;
    if (rotate <= 384) arrow_idx = 0;
    if (rotate < 128 || rotate > 1920) arrow_idx = 7;
    render->DrawQuad2D(game_ui_minimap_dirs[arrow_idx], ArtScale{center, scale}.rect({-3, -3}, game_ui_minimap_dirs[arrow_idx]->size()));
    render->ResetUIClipRect();
}

/**
 * @param offset                        Point of the minimap from its center, in art pixels.
 * @return                              Name of the building there outdoors, or of the map.
 */
static std::string minimapHintText(Pointi offset) {
    double v3;            // st7@1
    int v7;               // eax@4
    int global_coord_X;   // [sp+10h] [bp-1Ch]@1
    int global_coord_Y;   // [sp+14h] [bp-18h]@1

    std::string result;
    v3 = 1.0 / (float)((signed int)viewparams->uMinimapZoom * 0.000015258789);
    global_coord_X =
        (int64_t)((double)offset.x * v3 + (double)pParty->pos.x);
    global_coord_Y =
        (int64_t)((double)pParty->pos.y - (double)offset.y * v3);
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR ||
        pOutdoor->pBModels.empty()) {
        if (engine->_currentLoadedMapId == MAP_INVALID) {
            result = "No Maze Info for this maze on file!";
        } else {
            result = pMapTable->pInfos[engine->_currentLoadedMapId].name;
        }
    } else {
        for (BSPModel &model : pOutdoor->pBModels) {
            v7 = Vec2i((int)model.boundingCenter.x - global_coord_X,
                       (int)model.boundingCenter.y - global_coord_Y).length();
            if (v7 < 2 * model.boundingRadius) {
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
                if (!result.empty())
                    return result;
            }
        }
        if (engine->_currentLoadedMapId == MAP_INVALID) {
            result = "No Maze Info for this maze on file!";
        } else {
            result = pMapTable->pInfos[engine->_currentLoadedMapId].name;
        }
        return result;
    }
    return result;
}

std::optional<PopupSubject> MinimapWidget::popupSubjectAt(Pointi point) {
    std::string hint = minimapHintText(ArtScale{mapRect().center(), art().factor}.toArt(point));
    return !hint.empty() ? std::optional(hintSubject(std::move(hint), 256, POPUP_OVER_VIEW)) : std::nullopt;
}

void MinimapWidget::paint(Renderer *renderer) {
    if (Recti map = mapRect(); !map.isEmpty())
        drawMinimap(map, art().factor, viewparams->uMinimapZoom);
}

Recti MinimapWidget::mapRect() const {
    Recti content = layout()->contentRect();
    return Recti(rect().topLeft() + content.topLeft(), content.size());
}
