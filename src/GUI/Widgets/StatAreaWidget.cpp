#include "StatAreaWidget.h"

#include <optional>

#include "Engine/Party.h"

std::optional<PopupSubject> StatAreaWidget::popupSubjectAt(Pointi point) {
    return pParty->hasActiveCharacter() ? std::optional(statSubject(_stat)) : std::nullopt;
}
