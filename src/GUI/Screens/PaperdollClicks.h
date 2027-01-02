#pragma once

#include "Engine/Objects/ItemEnums.h"

#include "Library/Geometry/Point.h"

/**
 * Handles a left click on the active character's paperdoll. Equips or uses the held item, or picks up the clicked one.
 *
 * @param point                         Mouse position in art pixels from the paperdoll's top left corner.
 * @param clickedSlot                   Slot the paperdoll shows at the point, see `PaperdollWidget::leftClicked()`.
 * @param ringViewShown                 Whether the paperdoll shows the close-up of the hands.
 * @offset 0x468F8A
 */
void OnPaperdollLeftClick(Pointi point, ItemSlot clickedSlot, bool ringViewShown);
