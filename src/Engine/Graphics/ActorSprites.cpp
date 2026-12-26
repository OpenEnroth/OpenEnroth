#include "ActorSprites.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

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
#include "Indoor.h"
#include "Lighting.h"
#include "LightsStack.h"
#include "SpriteEnumFunctions.h"
#include "Sprites.h"
#include "Vis.h"

namespace {
struct ActorSprite {
    SpriteFrame *frame = nullptr;
    GraphicsImage *image = nullptr;
    Vec3f pos; // Middle of the lower edge.
    Vec2f scale;
    BillboardFlags flags;
};
} // namespace

/**
 * @param actor                         Actor to check.
 * @return                              Whether the actor is in a sector that the camera sees, or outdoors between the
 *                                      sides of the view.
 */
static bool isInView(const Actor &actor) {
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        std::span<const int> sectors(pBspRenderer->pVisibleSectorIDs_toDrawDecorsActorsEtcFrom.data(), pBspRenderer->uNumVisibleNotEmptySectors);
        return std::ranges::contains(sectors, actor.sectorId);
    }
    return IsCylinderInFrustum(actor.pos, actor.radius);
}

/**
 * @param actor                         Summoned actor that is still materializing.
 * @return                              Whether it rises from the ground, instead of showing the summoning effect.
 */
static bool materializesFromGround(const Actor &actor) {
    return actor.summonerId.type() == OBJECT_Actor && pActors[actor.summonerId.id()].monsterInfo.specialAbilityDamageDiceSides == 1;
}

/**
 * @param actor                         Actor to look at.
 * @return                              Sprite that the actor shows to the camera, or an empty result if its current
 *                                      frame has no picture.
 */
static std::optional<ActorSprite> actorSprite(Actor &actor) {
    Duration time = actor.currentActionTime;
    if (actor.currentActionAnimation == ANIM_Walking)
        time = actor.id * 32_ticks + (pParty->bTurnBasedModeOn ? animTimer : gameTimer)->time();
    if (actor.buffs[ACTOR_BUFF_STONED].Active() || actor.buffs[ACTOR_BUFF_PARALYZED].Active())
        time = 0_ticks;

    ActorSprite result;
    if (actor.aiState == Materializing && !materializesFromGround(actor)) {
        result.frame = pSpriteFrameTable->GetFrame(uSpriteID_Spell11, time);
    } else if (actor.aiState == Rising) {
        result.frame = pSpriteFrameTable->GetFrameReversed(actor.spriteIds[actor.currentActionAnimation], time);
    } else {
        result.frame = pSpriteFrameTable->GetFrame(actor.spriteIds[actor.currentActionAnimation], time);
    }
    if (result.frame->spriteName == "null")
        return {};

    int angleToCamera = TrigLUT.atan2(actor.pos.x - pCamera3D->vCameraPos.x, actor.pos.y - pCamera3D->vCameraPos.y);
    int octant = ((TrigLUT.uIntegerPi + (TrigLUT.uIntegerPi >> 3) + actor.yawAngle - angleToCamera) >> 8) & 7;
    result.image = result.frame->sprites[octant].get();

    result.flags = billboardFlagsForSprite(result.frame->flags, octant);
    if (actor.buffs[ACTOR_BUFF_STONED].Active())
        result.flags |= BILLBOARD_STONED;

    result.pos = actor.pos;
    if (actor.aiState == Materializing) {
        if (materializesFromGround(actor)) {
            float depth = (1.0 - (double)actor.currentActionTime.ticks() / (double)actor.currentActionLength.ticks()) * (double)(2 * actor.height);
            result.pos.z = std::min(result.pos.z - floorf(depth + 0.5f), actor.pos.z);
        } else {
            result.pos.z += floorf(actor.height * 0.5f + 0.5f);
        }
    }

    result.scale = Vec2f(result.frame->scale, result.frame->scale);
    if (actor.buffs[ACTOR_BUFF_SHRINK].Active() && actor.buffs[ACTOR_BUFF_SHRINK].power > 0) {
        result.scale.y /= actor.buffs[ACTOR_BUFF_SHRINK].power;
    } else if (actor.massDistortionTime) {
        result.scale.y *= engine->spell_fx_renedrer->_4A806F_get_mass_distortion_value(&actor);
    }
    return result;
}

void PrepareActorsDrawList() {
    for (Actor &actor : pActors) {
        actor.attributes &= ~ACTOR_VISIBLE;
        if (actor.aiState == Removed || actor.aiState == Disabled)
            continue;

        if (uNumBillboardsToDraw >= pBillboardRenderList.size()) {
            MM_WARNING("Billboards Full");
            return;
        }

        if (!isInView(actor))
            continue;

        if (actor.aiState == Materializing && materializesFromGround(actor))
            engine->spell_fx_renedrer->_4A7F74(actor.pos.x, actor.pos.y, actor.pos.z);

        std::optional<ActorSprite> sprite = actorSprite(actor);
        if (!sprite)
            continue;

        if (sprite->frame->glowRadius)
            pMobileLightsStack->AddLight(sprite->pos, actor.sectorId, sprite->frame->glowRadius, colorTable.White, _4E94D3_light_type);

        if (render->AddBillboardIfVisible(sprite->image, sprite->frame->paletteId, sprite->pos, sprite->scale, sprite->flags, Pid(OBJECT_Actor, actor.id), actor.sectorId)) {
            actor.attributes |= ACTOR_VISIBLE;
            // TODO(pskelton): drop tint color anyway?
            pBillboardRenderList[uNumBillboardsToDraw - 1].sTintColor = pMonsterTable->monsters[actor.monsterInfo.id].tintColor;
        }
    }
}

std::vector<Actor *> visibleActors(int depth) {
    engine->updateCamera();
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR)
        updateVisibleSectors();

    std::vector<std::pair<int, Actor *>> result; // With the distance along the view.
    for (Actor &actor : pActors) {
        if (actor.aiState == Dead || actor.aiState == Dying || actor.aiState == Removed || actor.aiState == Disabled || actor.aiState == Materializing)
            continue;
        if (!isInView(actor))
            continue;

        std::optional<ActorSprite> sprite = actorSprite(actor);
        if (!sprite)
            continue;
        std::optional<RenderBillboard> billboard = pCamera3D->projectSprite(sprite->image, sprite->pos, sprite->scale);
        if (billboard && engine->vis->DoesRayIntersectBillboard(depth, *billboard))
            result.emplace_back(billboard->view_space_z, &actor);
    }

    std::ranges::stable_sort(result, {}, &std::pair<int, Actor *>::first);
    return result | std::views::values | std::ranges::to<std::vector>();
}
