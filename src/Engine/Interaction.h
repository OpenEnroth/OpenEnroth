#pragma once

#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

void ItemInteraction(int item_id);
bool CanInteractWithActor(int id);
void InteractWithActor(int id);
void DecorationInteraction(int id, Pid pid);

/**
 * Interacts with what the party faces, as on a Space press.
 *
 * @param pid                           Sprite, actor, decoration or face the pick found.
 * @param point                         Where the pick ray hit `pid`, zero unless it's a face.
 */
void DoInteractionWithTopmostZObject(Pid pid, Vec3f point);
