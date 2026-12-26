#pragma once

#include <optional>

#include "GUI/Toolkit/Widget.h"

#include "Library/Geometry/Point.h"

#include "PopupSource.h"
#include "StatPopup.h"

/**
 * Invisible area of a stat of the active character. A right press on it opens the popup that describes the stat.
 */
class StatAreaWidget : public Widget, public PopupSource {
 public:
    explicit StatAreaWidget(CharacterStat stat) : _stat(stat) {}

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 private:
    CharacterStat _stat;
};
