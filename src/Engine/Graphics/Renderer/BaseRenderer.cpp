#include "BaseRenderer.h"

#include <algorithm>
#include <cassert>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/SpellFxRenderer.h"

#include "Engine/Objects/Actor.h"

#include "Engine/Graphics/Camera.h"
#include "Engine/Graphics/Lighting.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/EngineGlobals.h"

#include "Library/Logger/Logger.h"

#include "Utility/Memory/MemSet.h"

void BaseRenderer::Initialize() {
    updateRenderDimensions();
}

unsigned int BaseRenderer::NextBillboardIndex() {
    if (uNumBillboardsToDraw >= MAX_BILLBOARDS_D3D)
        return 0;

    int index = uNumBillboardsToDraw++;
    pSortedBillboardRenderListD3D[index] = &pBillboardRenderListD3D[index];

    return index;
}

void BaseRenderer::SortBillboards() {
    // we need to loop over all billboards from farthest to nearest
    std::stable_sort(pSortedBillboardRenderListD3D.begin(), pSortedBillboardRenderListD3D.begin() + uNumBillboardsToDraw,
        [](const auto& a, const auto& b) {
            return a->view_space_z < b->view_space_z;
        });
}


void BaseRenderer::TransformBillboards() {
    for (unsigned int i = 0; i < ::uNumBillboardsToDraw; ++i) {
        RenderBillboard *p = &pBillboardRenderList[i];
        if (p->sprite) {
            TransformBillboard(p, i);
        } else {
            MM_TRACE("Billboard with no sprite!");
        }
    }
}

Color BlendColors(Color a1, Color a2) {
    int alpha = (a1.a * a2.a + 127) / 255;
    int blue = (a1.b * a2.b + 127) / 255;
    int green = (a1.g * a2.g + 127) / 255;
    int red = (a1.r * a2.r + 127) / 255;
    return Color(red, green, blue, alpha);
}

void BaseRenderer::TransformBillboard(const RenderBillboard *pBillboard, int parent) {
    GraphicsImage *sprite = pBillboard->sprite;
    assert(sprite);

    unsigned int billboard_index = NextBillboardIndex();
    RenderBillboardD3D *billboard = &pBillboardRenderListD3D[billboard_index];

    float scr_proj_x = pBillboard->screenspace_projection_factor.x;
    float scr_proj_y = pBillboard->screenspace_projection_factor.y;

    int dimming_level = pBillboard->dimming_level;
    Color diffuse = ::GetActorTintColor(dimming_level, 0, pBillboard->view_space_z, 0, pBillboard);

    bool opaquetest = false;
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        opaquetest = pBillboard->sTintColor.a;
    } else {
        opaquetest = dimming_level & 0xFF000000;
    }

    if (config->graphics.Tinting.value() && pBillboard->sTintColor.c32() & 0x00FFFFFF) {
        diffuse = BlendColors(pBillboard->sTintColor, diffuse);
        if (opaquetest)
            diffuse = Color(diffuse.r / 2, diffuse.g / 2, diffuse.b / 2, 0);
    }

    if (opaquetest) {
        billboard->opacity = RenderBillboardD3D::Opaque_3;
    } else {
        billboard->opacity = RenderBillboardD3D::Transparent;
    }

    float point_x = sprite->width() / 2;
    float point_y = sprite->height();
    if (pBillboard->flags & BILLBOARD_MIRRORED) point_x *= -1.f;
    billboard->pQuads[0].diffuse = diffuse;
    billboard->pQuads[0].pos.x = pBillboard->screenPos.x - point_x * scr_proj_x;
    billboard->pQuads[0].pos.y = pBillboard->screenPos.y - point_y * scr_proj_y;
    billboard->pQuads[0].pos.z = pBillboard->view_space_z;
    billboard->pQuads[0].texcoord.x = 0.f;
    billboard->pQuads[0].texcoord.y = 0.f;

    point_x = sprite->width() / 2;
    point_y = 0;
    if (pBillboard->flags & BILLBOARD_MIRRORED) point_x = point_x * -1.f;
    billboard->pQuads[1].diffuse = diffuse;
    billboard->pQuads[1].pos.x = pBillboard->screenPos.x - point_x * scr_proj_x;
    billboard->pQuads[1].pos.y = pBillboard->screenPos.y - point_y * scr_proj_y;
    billboard->pQuads[1].pos.z = pBillboard->view_space_z;
    billboard->pQuads[1].texcoord.x = 0.f;
    billboard->pQuads[1].texcoord.y = 1.f;

    point_x = sprite->width() / 2;
    point_y = 0;
    if (pBillboard->flags & BILLBOARD_MIRRORED) point_x *= -1.f;
    billboard->pQuads[2].diffuse = diffuse;
    billboard->pQuads[2].pos.x = pBillboard->screenPos.x + point_x * scr_proj_x;
    billboard->pQuads[2].pos.y = pBillboard->screenPos.y - point_y * scr_proj_y;
    billboard->pQuads[2].pos.z = pBillboard->view_space_z;
    billboard->pQuads[2].texcoord.x = 1.f;
    billboard->pQuads[2].texcoord.y = 1.f;

    point_x = sprite->width() / 2;
    point_y = sprite->height();
    if (pBillboard->flags & BILLBOARD_MIRRORED) point_x *= -1.f;
    billboard->pQuads[3].diffuse = diffuse;
    billboard->pQuads[3].pos.x = pBillboard->screenPos.x + point_x * scr_proj_x;
    billboard->pQuads[3].pos.y = pBillboard->screenPos.y - point_y * scr_proj_y;
    billboard->pQuads[3].pos.z = pBillboard->view_space_z;
    billboard->pQuads[3].texcoord.x = 1.f;
    billboard->pQuads[3].texcoord.y = 0.f;

    billboard->uNumVertices = 4;

    billboard->texture = sprite;
    billboard->view_space_z = pBillboard->view_space_z;
    billboard->view_space_L2 = pBillboard->view_space_L2;
    billboard->sParentBillboardID = parent;
    billboard->paletteId = pBillboard->uPaletteId;
}

bool BaseRenderer::AddBillboardIfVisible(Ptr<GraphicsImage> sprite, int palette, const Vec3f& pos, const Vec2f& scale, BillboardFlags flags, Pid id, int sector) {
    assert(sprite != nullptr); // TODO(pskelton): replace with a warning and return false.

    if (::uNumBillboardsToDraw >= pBillboardRenderList.size())
        return false;

    Vec3f viewspace;
    if (pCamera3D->ViewClip(pos, &viewspace)) {
        Vec2f projected = pCamera3D->Project(viewspace);
        Vec2f billScale = scale * pCamera3D->ViewPlaneDistPixels / viewspace.x;
        float billboardWidth = billScale.x * sprite->width();
        float billboardHeight = billScale.y * sprite->height();
        Rectf billboardRect(projected.x - billboardWidth / 2, projected.y - billboardHeight, billboardWidth, billboardHeight);

        if (pViewport.intersects(billboardRect)) {
            RenderBillboard& bill = pBillboardRenderList[::uNumBillboardsToDraw++];

            bill.sprite = sprite;
            bill.worldPos = pos;
            bill.screenPos = projected;
            bill.view_space_z = viewspace.x;
            bill.view_space_L2 = viewspace.length();
            bill.screenspace_projection_factor = billScale;
            bill.uPaletteId = palette;
            bill.flags = flags;
            bill.uIndoorSectorID = sector;
            bill.object_pid = id;
            bill.dimming_level = 0;
            bill.sTintColor = Color();
            return true;
        }
    }
    return false;
}

void BaseRenderer::MakeParticleBillboardAndPush(const Particle& p) {
    unsigned int billboard_index = NextBillboardIndex();
    RenderBillboardD3D *billboard = &pBillboardRenderListD3D[billboard_index];

    billboard->opacity = RenderBillboardD3D::Opaque_1;
    billboard->view_space_z = p.view_space_z;
    billboard->view_space_L2 = p.view_space_L2;
    billboard->sParentBillboardID = -1;
    billboard->texture = p.type & ParticleType_Diffuse ? nullptr : p.texture;
    billboard->paletteId = p.paletteID;
    billboard->uNumVertices = 4;

    float acos = std::cos(p.angle); // TODO(captainurist): taking cos of an INT angle? WTF?
    float asin = std::sin(p.angle);

    {
        float v16 = -12.f;
        float v17 = -12.f;
        billboard->pQuads[0].pos.x = (acos * v16 - asin * v17) * p.screenspace_scale + (float)p.uScreenSpaceX;
        billboard->pQuads[0].pos.y = (acos * v17 + asin * v16 - 12.f) * p.screenspace_scale + (float)p.uScreenSpaceY;
        billboard->pQuads[0].pos.z = p.view_space_z;
        billboard->pQuads[0].diffuse = p.fadedColor;
        billboard->pQuads[0].texcoord.x = 0.f;
        billboard->pQuads[0].texcoord.y = 0.f;
    }

    {
        float v31 = -12;
        float v32 = 12;
        billboard->pQuads[1].pos.x = (acos * v31 - asin * v32) * p.screenspace_scale + (float)p.uScreenSpaceX;
        billboard->pQuads[1].pos.y = (acos * v32 + asin * v31 - 12.f) * p.screenspace_scale + (float)p.uScreenSpaceY;
        billboard->pQuads[1].pos.z = p.view_space_z;
        billboard->pQuads[1].diffuse = p.fadedColor;
        billboard->pQuads[1].texcoord.x = 0.0;
        billboard->pQuads[1].texcoord.y = 1.0;
    }

    {
        float v23 = 12;
        float v24 = 12;
        billboard->pQuads[2].pos.x = (acos * v23 - asin * v24) * p.screenspace_scale + (float)p.uScreenSpaceX;
        billboard->pQuads[2].pos.y = (acos * v24 + asin * v23 - 12.f) * p.screenspace_scale + (float)p.uScreenSpaceY;
        billboard->pQuads[2].pos.z = p.view_space_z;
        billboard->pQuads[2].diffuse = p.fadedColor;
        billboard->pQuads[2].texcoord.x = 1.0;
        billboard->pQuads[2].texcoord.y = 1.0;
    }

    {
        float v39 = 12;
        float v40 = -12;
        billboard->pQuads[3].pos.x = (acos * v39 - asin * v40) * p.screenspace_scale + (float)p.uScreenSpaceX;
        billboard->pQuads[3].pos.y = (acos * v40 + asin * v39 - 12.f) * p.screenspace_scale + (float)p.uScreenSpaceY;
        billboard->pQuads[3].pos.z = p.view_space_z;
        billboard->pQuads[3].diffuse = p.fadedColor;
        billboard->pQuads[3].texcoord.x = 1.0;
        billboard->pQuads[3].texcoord.y = 0.0;
    }
}

//----- (004A4CC9) ---------------------------------------
void BaseRenderer::BillboardSphereSpellFX(SpellFX_Billboard *a1, Color diffuse) {
    // fireball / implosion sphere
    // TODO(pskelton): could draw in 3d rather than convert to billboard for ogl

    if (a1->uNumVertices < 3)
        return;

    float depth = 1000000.0;
    int index = 0;
    for (unsigned i = 0; i < (unsigned int)a1->uNumVertices; ++i) {
        if (a1->field_104[i].pos.z < depth) {
            depth = a1->field_104[i].pos.z;
            index = i;
        }
    }
    float view_space_L2 = a1->field_104[index].pos.length();

    unsigned int v5 = NextBillboardIndex();
    pBillboardRenderListD3D[v5].sParentBillboardID = -1;
    pBillboardRenderListD3D[v5].opacity = RenderBillboardD3D::Opaque_2;
    pBillboardRenderListD3D[v5].texture = nullptr;
    pBillboardRenderListD3D[v5].uNumVertices = a1->uNumVertices;
    pBillboardRenderListD3D[v5].paletteId = 0;
    pBillboardRenderListD3D[v5].view_space_z = depth;
    pBillboardRenderListD3D[v5].view_space_L2 = view_space_L2;

    pBillboardRenderListD3D[v5].pQuads[3].pos.x = 0.0f;
    pBillboardRenderListD3D[v5].pQuads[3].pos.y = 0.0f;
    pBillboardRenderListD3D[v5].pQuads[3].pos.z = 0.0f;

    for (unsigned int i = 0; i < (unsigned int)a1->uNumVertices; ++i) {
        pBillboardRenderListD3D[v5].pQuads[i].pos = a1->field_104[i].pos;

        Color v12;
        if (diffuse.a) {
            v12 = a1->field_104[i].diffuse;
        } else {
            v12 = diffuse;
        }
        pBillboardRenderListD3D[v5].pQuads[i].diffuse = v12;

        pBillboardRenderListD3D[v5].pQuads[i].texcoord.x = 0.5;
        pBillboardRenderListD3D[v5].pQuads[i].texcoord.y = 0.5;
    }
}

void BaseRenderer::DrawMonsterPortrait(const Recti &rc, SpriteFrame *Portrait, int Y_Offset) {
    Recti rct;
    rct.x = rc.x + 64 - Portrait->sprites[0]->width() / 2;
    rct.y = rc.y + Y_Offset;
    rct.w = Portrait->sprites[0]->width();
    rct.h = Portrait->sprites[0]->height();

    render->SetUIClipRect(rc);
    render->DrawImage(Portrait->sprites[0], rct, Portrait->paletteId);
    render->ResetUIClipRect();
}

void BaseRenderer::DrawSpecialEffectsQuad(Ptr<GraphicsImage> texture, int palette) {
    // TODO(captainurist): Old code used BR - TL (one less than actual width/height), preserving that behavior for now.
    Recti targetrect(pViewport.x, pViewport.y, pViewport.w - 1, pViewport.h - 1);
    DrawImage(texture, targetrect, palette, colorTable.MediumGrey);
}

void BaseRenderer::DrawBillboards_And_MaybeRenderSpecialEffects_And_EndScene() {
    render->DoRenderBillboards_D3D();
    engine->draw_debug_outlines();
    spell_fx_renderer->RenderSpecialEffects();
}

// TODO: should this be combined / moved out of render
std::vector<Actor*> BaseRenderer::getActorsInViewport(int pDepth) {
    std::vector<Actor*> foundActors;

    for (int i = 0; i < render->uNumBillboardsToDraw; i++) {
        int renderId = render->pSortedBillboardRenderListD3D[i]->sParentBillboardID;
        if(renderId == -1)
            continue; // E.g. spell particle.

        Pid pid = pBillboardRenderList[renderId].object_pid;
        if (pid.type() == OBJECT_Actor) {
            if (pBillboardRenderList[renderId].view_space_z <= pDepth) {
                int id = pid.id();
                if (pActors[id].aiState != Dead &&
                    pActors[id].aiState != Dying &&
                    pActors[id].aiState != Removed &&
                    pActors[id].aiState != Disabled &&
                    pActors[id].aiState != Materializing) {
                    if (vis->DoesRayIntersectBillboard(static_cast<float>(pDepth), i))
                        foundActors.push_back(&pActors[id]);
                }
            }
        }
    }
    return foundActors;
}

bool BaseRenderer::Reinitialize(bool firstInit) {
    updateRenderDimensions();
    return true;
}

Sizei BaseRenderer::GetRenderDimensions() {
    return outputRender;
}

Sizei BaseRenderer::GetPresentDimensions() {
    return outputPresent;
}

void BaseRenderer::updateRenderDimensions() {
    outputPresent = window->size();

    if (config->graphics.RenderFilter.value() != 0) {
        outputRender = {config->graphics.RenderWidth.value(), config->graphics.RenderHeight.value()};
    } else {
        outputRender = outputPresent;
    }

    // Set viewport from config values (inclusive TL/BR coordinates).
    int tlX = config->graphics.ViewPortX1.value();  // 8 in vanilla
    int tlY = config->graphics.ViewPortY1.value();  // 8 in vanilla
    int brX = outputRender.w - config->graphics.ViewPortX2.value();  // 468 in vanilla
    int brY = outputRender.h - config->graphics.ViewPortY2.value();  // 352 in vanilla
    pViewport = Recti(tlX, tlY, brX - tlX + 1, brY - tlY + 1);
}

Pointi BaseRenderer::MapToRender(Pointi position) {
    Sizef renDims = { (float)GetRenderDimensions().w, (float)GetRenderDimensions().h };
    Sizef prDims = { (float)GetPresentDimensions().w, (float)GetPresentDimensions().h };
    Pointi result = position;

    if (renDims != prDims) {
        Sizef ratioCorections = { prDims.w / renDims.w, prDims.h / renDims.h };
        float ratioCorrection = std::min(ratioCorections.w, ratioCorections.h);

        float w = renDims.w * ratioCorrection;
        float h = renDims.h * ratioCorrection;

        result.x = std::round((position.x - (prDims.w / 2 - w / 2)) / ratioCorrection);
        result.y = std::round((position.y - (prDims.h / 2 - h / 2)) / ratioCorrection);
    }

    return result;
}

Pointi BaseRenderer::MapToPresent(Pointi position) {
    Sizef renDims = { (float)GetRenderDimensions().w, (float)GetRenderDimensions().h };
    Sizef prDims = { (float)GetPresentDimensions().w, (float)GetPresentDimensions().h };
    Pointi result = position;

    if (renDims != prDims) {
        Sizef ratioCorections = { prDims.w / renDims.w, prDims.h / renDims.h };
        float ratioCorrection = std::min(ratioCorections.w, ratioCorections.h);

        float w = renDims.w * ratioCorrection;
        float h = renDims.h * ratioCorrection;

        result.x = std::round(position.x * ratioCorrection + (prDims.w / 2 - w / 2));
        result.y = std::round(position.y * ratioCorrection + (prDims.h / 2 - h / 2));
    }

    return result;
}
