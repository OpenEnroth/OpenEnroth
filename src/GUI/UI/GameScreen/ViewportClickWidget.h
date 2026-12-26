#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/Button.h"

/**
 * Button over the 3D view. A right press on a monster or on an item in the world opens its popup.
 */
class ViewportClickWidget : public Button, public PopupSource {
 public:
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
};
