#include "StatRowWidget.h"

#include <optional>

#include "Engine/Party.h"

#include "StatPopup.h"

std::optional<PopupSubject> StatRowWidget::popupSubjectAt(Pointi point) {
    return pParty->hasActiveCharacter() ? std::optional(statSubject(_row)) : std::nullopt;
}
