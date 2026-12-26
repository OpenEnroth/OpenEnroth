#include "ViewportClickWidget.h"

#include <optional>

#include "Engine/Engine.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Objects/SpriteObject.h"

#include "GUI/UI/Popups/ItemPopup.h"
#include "GUI/UI/Popups/MonsterPopup.h"

std::optional<PopupSubject> ViewportClickWidget::popupSubjectAt(Pointi point) {
    Pid pid = engine->PickMouseForInfo().pid;
    if (pid.type() == OBJECT_Actor)
        return monsterSubject(pid.id());
    if (pid.type() == OBJECT_Sprite && !(pObjectTable->pObjects[pSpriteObjects[pid.id()].uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE))
        return itemSubject(&pSpriteObjects[pid.id()].containing_item);
    return std::nullopt;
}

bool ViewportClickWidget::mousePressEvent(const PlatformMouseEvent *event) {
    if (event->button != BUTTON_LEFT)
        return false;
    _clicked.emit(); // Can destroy the widget.
    return true;
}
