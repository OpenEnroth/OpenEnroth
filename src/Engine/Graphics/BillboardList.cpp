#include "BillboardList.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <optional>

#include "Engine/Engine.h"
#include "Engine/SpellFxRenderer.h"

#include "Library/Logger/Logger.h"

#include "Camera.h"
#include "Image.h"
#include "Indoor.h"
#include "Lighting.h"
#include "ParticleEngine.h"

void BillboardList::clear() {
    _numSprites = 0;
    _numBillboards = 0;
}

RenderBillboardD3D *BillboardList::nextBillboard() {
    if (_numBillboards >= MAX_BILLBOARDS)
        return nullptr;

    int index = _numBillboards++;
    _sortedBillboards[index] = &_billboards[index];

    return &_billboards[index];
}

void BillboardList::SortBillboards() {
    // we need to loop over all billboards from farthest to nearest
    std::stable_sort(_sortedBillboards.begin(), _sortedBillboards.begin() + _numBillboards,
        [](const auto& a, const auto& b) {
            return a->view_space_z < b->view_space_z;
        });
}


void BillboardList::TransformBillboards() {
    for (unsigned int i = 0; i < _numSprites; ++i) {
        RenderBillboard *p = &_sprites[i];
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

void BillboardList::TransformBillboard(const RenderBillboard *pBillboard, int parent) {
    GraphicsImage *sprite = pBillboard->sprite;
    assert(sprite);

    RenderBillboardD3D *billboard = nextBillboard();
    if (!billboard)
        return;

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

    if (engine->config->graphics.Tinting.value() && pBillboard->sTintColor.c32() & 0x00FFFFFF) {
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

bool BillboardList::AddBillboardIfVisible(Ptr<GraphicsImage> sprite, int palette, const Vec3f& pos, const Vec2f& scale, BillboardFlags flags, Pid id, int sector) {
    assert(sprite != nullptr); // TODO(pskelton): replace with a warning and return false.

    if (_numSprites >= _sprites.size())
        return false;

    std::optional<RenderBillboard> billboard = pCamera3D->projectSprite(sprite, pos, scale);
    if (!billboard)
        return false;

    billboard->uPaletteId = palette;
    billboard->flags = flags;
    billboard->uIndoorSectorID = sector;
    billboard->object_pid = id;
    _sprites[_numSprites++] = *billboard;
    return true;
}

void BillboardList::MakeParticleBillboardAndPush(const Particle& p) {
    RenderBillboardD3D *billboard = nextBillboard();
    if (!billboard)
        return;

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
void BillboardList::BillboardSphereSpellFX(SpellFX_Billboard *a1, Color diffuse) {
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

    RenderBillboardD3D *billboard = nextBillboard();
    if (!billboard)
        return;

    billboard->sParentBillboardID = -1;
    billboard->opacity = RenderBillboardD3D::Opaque_2;
    billboard->texture = nullptr;
    billboard->uNumVertices = a1->uNumVertices;
    billboard->paletteId = 0;
    billboard->view_space_z = depth;
    billboard->view_space_L2 = view_space_L2;

    billboard->pQuads[3].pos.x = 0.0f;
    billboard->pQuads[3].pos.y = 0.0f;
    billboard->pQuads[3].pos.z = 0.0f;

    for (unsigned int i = 0; i < (unsigned int)a1->uNumVertices; ++i) {
        billboard->pQuads[i].pos = a1->field_104[i].pos;

        Color v12;
        if (diffuse.a) {
            v12 = a1->field_104[i].diffuse;
        } else {
            v12 = diffuse;
        }
        billboard->pQuads[i].diffuse = v12;

        billboard->pQuads[i].texcoord.x = 0.5;
        billboard->pQuads[i].texcoord.y = 0.5;
    }
}
