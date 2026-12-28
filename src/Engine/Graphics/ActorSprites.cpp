#include "ActorSprites.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <optional>
#include <ranges>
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
#include "LocationFunctions.h"
#include "SpriteEnumFunctions.h"
#include "Sprites.h"
#include "Vis.h"

struct ActorSprite {
    SpriteFrame *frame = nullptr;
    GraphicsImage *image = nullptr;
    Vec3f pos; // Middle of the lower edge.
    Vec2f scale;
    BillboardFlags flags;
};

/**
 * @param actor                         Actor to check.
 * @return                              Whether the actor was just summoned and is still coming out of the ground. Other
 *                                      summoned monsters appear as a ball of fire.
 */
static bool materializesFromGround(const Actor &actor) {
    // TODO(captainurist): Should be a flag. It's 1 for "Summon,ground,..." in monsters.txt, 0 for "Summon,air,...".
    return actor.aiState == Materializing && actor.summonerId.type() == OBJECT_Actor && pActors[actor.summonerId.id()].monsterInfo.specialAbilityDamageDiceSides == 1;
}

/**
 * @param actor                         Actor to look at.
 * @return                              Factor for the height of the actor's sprite. Below 1 for a second after Mass
 *                                      Distortion hits, 1 otherwise.
 * @offset 0x4A806F
 */
static float massDistortionScale(const Actor &actor) {
    if (!actor.massDistortionTime)
        return 1.0f;

    assert(actor.massDistortionTime <= animTimer->time());

    // That's one hell of a weird animation curve: https://tinyurl.com/5zu7ex2p.
    float timeLeft = 1.0f - (animTimer->time() - actor.massDistortionTime).realtimeSecondsFloat();
    if (timeLeft > 0.5f)
        return 0.2f + (timeLeft - 0.5f) * (timeLeft - 0.5f) / 0.25f * 0.8f; // Down to a fifth of the height.
    if (timeLeft > 0)
        return 1.0f - timeLeft * timeLeft / 0.25f * 0.8f; // And back up.
    return 1.0f;
}

/**
 * @param actor                         Actor to look at.
 * @return                              Sprite that the actor shows to the camera, or an empty result if its monster has
 *                                      no sprite for the current animation.
 */
static std::optional<ActorSprite> actorSprite(const Actor &actor) {
    Duration time = actor.currentActionTime;
    if (actor.currentActionAnimation == ANIM_Walking)
        time = actor.id * 32_ticks + (pParty->bTurnBasedModeOn ? animTimer : gameTimer)->time(); // The offset keeps monsters from walking in step.
    if (actor.buffs[ACTOR_BUFF_STONED].Active() || actor.buffs[ACTOR_BUFF_PARALYZED].Active())
        time = 0_ticks;

    ActorSprite result;
    result.pos = actor.pos;
    int spriteId = actor.spriteIds[actor.currentActionAnimation];
    if (materializesFromGround(actor)) {
        float depth = (1.0 - (double)actor.currentActionTime.ticks() / (double)actor.currentActionLength.ticks()) * (double)(2 * actor.height);
        result.frame = pSpriteFrameTable->GetFrame(spriteId, time);
        result.pos.z = std::min(result.pos.z - floorf(depth + 0.5f), actor.pos.z);
    } else if (actor.aiState == Materializing) {
        result.frame = pSpriteFrameTable->GetFrame(uSpriteID_Spell11, time); // The ball of fire of Incinerate, spell number 11 in MM7 and MM8. MM6 has no such sprite.
        result.pos.z += floorf(actor.height * 0.5f + 0.5f);
    } else if (actor.aiState == Rising) {
        result.frame = pSpriteFrameTable->GetFrameReversed(spriteId, time);
    } else {
        result.frame = pSpriteFrameTable->GetFrame(spriteId, time);
    }
    if (result.frame->spriteName == "null")
        return {};

    int angleFromCamera = TrigLUT.atan2(actor.pos.x - pCamera3D->vCameraPos.x, actor.pos.y - pCamera3D->vCameraPos.y);
    int octant = ((TrigLUT.uIntegerPi + (TrigLUT.uIntegerPi >> 3) + actor.yawAngle - angleFromCamera) >> 8) & 7;
    result.image = result.frame->sprites[octant].get();

    result.flags = billboardFlagsForSprite(result.frame->flags, octant);
    if (actor.buffs[ACTOR_BUFF_STONED].Active())
        result.flags |= BILLBOARD_STONED;

    result.scale = Vec2f(result.frame->scale, result.frame->scale);
    if (actor.buffs[ACTOR_BUFF_SHRINK].Active() && actor.buffs[ACTOR_BUFF_SHRINK].power > 0) {
        result.scale.y /= actor.buffs[ACTOR_BUFF_SHRINK].power;
    } else {
        result.scale.y *= massDistortionScale(actor);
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

        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && !pBspRenderer->isSectorVisible(actor.sectorId))
            continue;

        if (materializesFromGround(actor))
            engine->spell_fx_renderer->addDustParticles(actor.pos.x, actor.pos.y, actor.pos.z);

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
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && !pBspRenderer->isSectorVisible(actor.sectorId))
            continue;
        if (!isPickableWithoutPointing(Pid(OBJECT_Actor, actor.id)))
            continue;

        std::optional<ActorSprite> sprite = actorSprite(actor);
        if (!sprite)
            continue;
        std::optional<RenderBillboard> billboard = pCamera3D->projectSprite(sprite->image, sprite->pos, sprite->scale);
        if (billboard && engine->vis->isBillboardInSight(depth, *billboard))
            result.emplace_back(billboard->view_space_z, &actor);
    }

    std::ranges::stable_sort(result, {}, &std::pair<int, Actor *>::first);
    return result | std::views::values | std::ranges::to<std::vector>();
}
