#pragma once

#include <optional>

#include "GUI/Toolkit/Widget.h"

#include "Library/Geometry/Point.h"

#include "PopupSource.h"

/**
 * Takes the mouse over a stat of the active character, for the popup that describes it. It draws nothing.
 */
class StatRowWidget : public Widget, public PopupSource {
 public:
    /**
     * @param row                       Number of the stat, see `statSubject()`.
     */
    explicit StatRowWidget(int row) : _row(row) {}

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 private:
    int _row;
};
