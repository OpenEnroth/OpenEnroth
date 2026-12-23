// SPDX-License-Identifier: MIT
// Part of the MM8 player program (project notes): the engine in serve mode, player-level commands only.
#include <fmt/format.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <queue>
#include <ranges>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <thread>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>
#include <cctype>
#include <magic_enum.hpp>

#include "Engine/Evt/EvtVariables.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Interaction.h"
#include "GUI/UI/UIStatusBar.h"
#include "Engine/Timer.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Tables/RosterTable.h"
#include "Utility/Exception.h"
#include "GUI/UI/Houses/Shops.h"
#include "GUI/UI/Houses/Tavern.h"
#include "GUI/UI/Houses/Temple.h"
#include "GUI/UI/Houses/Training.h"
#include "GUI/UI/UISpell.h"
#include "ScenarioReplay.h"

namespace mm8replay {

// The pitch a look from the party's eye at the actor's middle needs, in the engine's angle units.
int lookPitchTo(const Actor &actor) {
    Vec3f eye = pParty->pos;
    eye.z += pParty->eyeLevel;
    const float planar = std::hypot(actor.pos.x - eye.x, actor.pos.y - eye.y);
    const float aimZ = actor.pos.z + actor.height / 2.0f - eye.z;
    return static_cast<int>(std::lround(std::atan2(aimZ, planar) / (2.0f * 3.14159265f) * 2048.0f));
}

bool actorInView(const Actor &actor) {
    int bearingGame = angleDelta(yawToGame(yawToward(pParty->pos, actor.pos)), pParty->_viewYaw);
    if (std::abs(bearingGame * 360.0f / 2048.0f) > 90.0f)
        return false;
    if (distance3D(actor.pos, pParty->pos) - actor.radius <= kReflexMeleeReach)
        return true;  // Within melee reach `macro-shoot` takes the shot without a line-of-sight check.
    // What `aimBlocker` refuses is not in view: past the depth the pointer picks to, steeper than mouse look tilts, or behind geometry.
    if (distance3D(actor.pos, pParty->pos) > engine->config->gameplay.RangedAttackDepth.value() || std::abs(lookPitchTo(actor)) > kMouseLookPitch)
        return false;
    return Check_LineOfSight(actor.pos + Vec3f(0, 0, actor.height / 2.0f), pParty->pos + Vec3f(0, 0, pParty->eyeLevel));
}

bool actorLit(const Actor &actor) {
    constexpr int kDarkAmbientDimming = 24;  // of 31: the indoor sector's ambient dimming from which a room reads as dark. d06 reads 22 (lit), d05 reads 27 (dark).
    const bool dark = uCurrentlyLoadedLevelType == LEVEL_OUTDOOR
                          ? pWeather->bNight && !engine->IsUnderwater()
                          : actor.sectorId >= 0 && static_cast<size_t>(actor.sectorId) < pIndoor->sectors.size() &&
                                pIndoor->sectors[actor.sectorId].minAmbientLightLevel >= kDarkAmbientDimming;
    if (!dark)
        return true;
    const float dist = distance3D(actor.pos, pParty->pos) - actor.radius;
    if (dist <= kReflexMeleeReach)
        return true;
    if (!pParty->TorchlightActive())
        return false;
    const int baseRadius = uCurrentlyLoadedLevelType == LEVEL_OUTDOOR ? 1024 : engine->config->graphics.TorchlightDistance.value();
    return dist <= static_cast<float>(baseRadius * pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].power);
}

float viewDepth(const Vec3f &at) {
    pCamera3D->_viewPitch = pParty->_viewPitch;
    pCamera3D->_viewYaw = pParty->_viewYaw;
    pCamera3D->vCameraPos.x = pParty->pos.x - pParty->_yawGranularity * cosf(2 * M_PI * pParty->_viewYaw / 2048.0);
    pCamera3D->vCameraPos.y = pParty->pos.y - pParty->_yawGranularity * sinf(2 * M_PI * pParty->_viewYaw / 2048.0);
    pCamera3D->vCameraPos.z = pParty->pos.z + pParty->eyeLevel;
    pCamera3D->CalculateRotations(pParty->_viewYaw, pParty->_viewPitch);
    pCamera3D->CreateViewMatrixAndProjectionScale();
    return pCamera3D->ViewTransform(&at).x;
}

bool actorSeen(const Actor &actor) {
    // the camera draws nothing past its far clip, whatever the aim range reaches.
    return actorInView(actor) && actorLit(actor) && viewDepth(actor.pos) <= pCamera3D->GetFarClip();
}

bool groundItemSeen(SpriteObject &object) {
    if (object.spriteId == SPRITE_NULL || !object.uObjectDescID || object.IsUnpickable() || object.containing_item.itemId == ITEM_NULL)
        return false;
    if (distance3D(object.vPosition, pParty->pos) <= static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value()) &&
        std::abs(object.vPosition.z - pParty->pos.z) <= 256.0f)
        return true;  // Within reach on the same floor a player turns to it.
    const int bearingGame = angleDelta(yawToGame(yawToward(pParty->pos, object.vPosition)), pParty->_viewYaw);
    if (std::abs(bearingGame * 360.0f / 2048.0f) > 90.0f)
        return false;
    if (viewDepth(object.vPosition) > pCamera3D->GetFarClip())
        return false;
    return Check_LineOfSight(object.vPosition + Vec3f(0, 0, 40), pParty->pos + Vec3f(0, 0, pParty->eyeLevel));
}

}  // namespace mm8replay
