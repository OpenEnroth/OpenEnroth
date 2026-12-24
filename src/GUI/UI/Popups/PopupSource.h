#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "Library/Geometry/Point.h"

class PopupBox;

/**
 * Something a popup can be about, like an item in an inventory or a skill.
 */
struct PopupSubject {
    std::string name; // Tells it from the others that can be under the mouse.
    std::function<std::unique_ptr<PopupBox>()> open; // Makes the popup, called once when it opens. Can act, like identifying the item.
};

/**
 * Widget with popups for the right mouse button, see `PopupFilter`.
 */
class PopupSource {
 public:
    virtual ~PopupSource() = default;

    /**
     * @param point                     Point in window pixels, over the widget or one in it.
     * @return                          What the popup for a right press there is about, or nothing when there's none.
     */
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) = 0;
};
