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
 * @param pid                           Object to interact with.
 * @param point                         Where the pick ray hit it.
 */
void DoInteractionWithTopmostZObject(Pid pid, Vec3f point);
