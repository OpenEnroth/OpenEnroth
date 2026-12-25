#include "ActorSprites.h"

#include <cmath>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Party.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Tables/MonsterTable.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "Library/Logger/Logger.h"

#include "Utility/Math/TrigLut.h"

#include "BspRenderer.h"
#include "Camera.h"
#include "Lighting.h"
#include "LightsStack.h"
#include "LocationFunctions.h"
#include "SpriteEnumFunctions.h"
#include "Sprites.h"
#include "Vis.h"

void PrepareActorsDrawList() {
    unsigned int Angle_To_Cam;
    Duration Cur_Action_Time;
    SpriteFrame *frame;
    int Sprite_Octant;

    for (int i = 0; i < pActors.size(); ++i) {
        pActors[i].attributes &= ~ACTOR_VISIBLE;
        if (pActors[i].aiState == Removed || pActors[i].aiState == Disabled)
            continue;

        if (uNumBillboardsToDraw >= pBillboardRenderList.size()) {
            MM_WARNING("Billboards Full");
            return;
        }

        // view culling
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            bool onlist = false;
            for (unsigned j = 0; j < pBspRenderer->uNumVisibleNotEmptySectors; j++) {
                if (pBspRenderer->pVisibleSectorIDs_toDrawDecorsActorsEtcFrom[j] == pActors[i].sectorId) {
                    onlist = true;
                    break;
                }
            }
            if (!onlist) continue;
        } else {
            if (!IsCylinderInFrustum(pActors[i].pos, pActors[i].radius)) continue;
        }

        Angle_To_Cam = TrigLUT.atan2(pActors[i].pos.x - pCamera3D->vCameraPos.x, pActors[i].pos.y - pCamera3D->vCameraPos.y);
        Sprite_Octant = ((signed int)(TrigLUT.uIntegerPi +
                                      ((signed int)TrigLUT.uIntegerPi >> 3) + pActors[i].yawAngle -
                                      Angle_To_Cam) >> 8) & 7;

        Cur_Action_Time = pActors[i].currentActionTime;
        if (pParty->bTurnBasedModeOn) {
            if (pActors[i].currentActionAnimation == ANIM_Walking)
                Cur_Action_Time = i * 32_ticks + animTimer->time();
        } else {
            if (pActors[i].currentActionAnimation == ANIM_Walking)
                Cur_Action_Time = i * 32_ticks + gameTimer->time();
        }

        if (pActors[i].buffs[ACTOR_BUFF_STONED].Active() ||
            pActors[i].buffs[ACTOR_BUFF_PARALYZED].Active())
            Cur_Action_Time = 0_ticks;

        Vec3f posMod = pActors[i].pos;
        int v49 = 0;
        float v4 = 0.0f;
        if (pActors[i].aiState == Materializing) {
            if (pActors[i].summonerId.type() != OBJECT_Actor ||
                pActors[pActors[i].summonerId.id()]
                .monsterInfo.specialAbilityDamageDiceSides != 1) {
                posMod.z += floorf(pActors[i].height * 0.5f + 0.5f);
            } else {
                v49 = 1;
                engine->spell_fx_renedrer->_4A7F74(pActors[i].pos.x, pActors[i].pos.y, posMod.z);
                v4 = (1.0 - (double)pActors[i].currentActionTime.ticks() /
                            (double)pActors[i].currentActionLength.ticks()) *
                     (double)(2 * pActors[i].height);
                posMod.z -= floorf(v4 + 0.5f);
                if (posMod.z > pActors[i].pos.z) posMod.z = pActors[i].pos.z;
            }
        }


        if (pActors[i].aiState == Materializing && !v49) {
            frame = pSpriteFrameTable->GetFrame(uSpriteID_Spell11, Cur_Action_Time);
        } else if (pActors[i].aiState == Rising) {
            frame = pSpriteFrameTable->GetFrameReversed(pActors[i].spriteIds[pActors[i].currentActionAnimation], Cur_Action_Time);
        } else {
            frame = pSpriteFrameTable->GetFrame(
                pActors[i].spriteIds[pActors[i].currentActionAnimation], Cur_Action_Time);
        }

        // no sprite frame to draw
        if (frame->spriteName == "null") continue;


        if (frame->glowRadius) {
            pMobileLightsStack->AddLight(posMod, pActors[i].sectorId, frame->glowRadius, colorTable.White,
                                         _4E94D3_light_type);
        }

        BillboardFlags flags = billboardFlagsForSprite(frame->flags, Sprite_Octant);
        if (pActors[i].buffs[ACTOR_BUFF_STONED].Active())
            flags |= BILLBOARD_STONED;

        Vec2f billScale = { frame->scale, frame->scale };
        if (pActors[i].buffs[ACTOR_BUFF_SHRINK].Active() && pActors[i].buffs[ACTOR_BUFF_SHRINK].power > 0) {
            billScale.y /= pActors[i].buffs[ACTOR_BUFF_SHRINK].power;
        } else if (pActors[i].massDistortionTime) {
            billScale.y *= engine->spell_fx_renedrer->_4A806F_get_mass_distortion_value(&pActors[i]);
        }

        if (render->AddBillboardIfVisible(frame->sprites[Sprite_Octant], frame->paletteId, posMod, billScale, flags, Pid(OBJECT_Actor, i), pActors[i].sectorId)) {
            pActors[i].attributes |= ACTOR_VISIBLE;
            // TODO(pskelton): drop tint color anyway?
            pBillboardRenderList[uNumBillboardsToDraw - 1].sTintColor = pMonsterTable->monsters[pActors[i].monsterInfo.id].tintColor;
        }
    }
}
