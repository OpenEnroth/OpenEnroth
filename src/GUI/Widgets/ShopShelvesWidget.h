#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include "Engine/Data/HouseEnums.h"

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ImageWidget.h"

#include "Library/Geometry/Point.h"
#include "Library/Signals/Signal.h"

#include "PopupSource.h"

class GraphicsImage;

/**
 * The shelves of a shop or a guild in a 460 by 344 view panel, with the items on them where vanilla draws them.
 */
class ShopShelvesWidget : public CanvasWidget, public PopupSource {
 public:
    /**
     * @param type                      Type of the shop or the guild, for the art of the shelves.
     */
    explicit ShopShelvesWidget(HouseType type);
    virtual ~ShopShelvesWidget() override;

    /**
     * @param slot                      Slot in the shop.
     * @param image                     Picture of the item in the slot, or null when it's empty.
     * @param position                  Top left corner of the picture where vanilla draws it on the 640x480 screen.
     */
    void setItem(int slot, std::shared_ptr<GraphicsImage> image, Pointi position);

    /**
     * @return                          Slot of the item that shows under the mouse, else of the topmost one whose
     *                                  picture covers the mouse with a transparent pixel, or -1 when there's none.
     */
    [[nodiscard]] int hoveredItem() const;

    /**
     * @return                          Signal with the slot of an item that the player clicks.
     */
    [[nodiscard]] SignalView<int> &itemClicked() {
        return _itemClicked;
    }

    /**
     * @param subject                   Function that returns what the popup of the item in a slot is about, or nothing
     *                                  when there's none.
     */
    void setItemPopup(std::function<std::optional<PopupSubject>(int slot)> subject) {
        _itemSubject = std::move(subject);
    }

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

 private:
    [[nodiscard]] int itemAt(Pointi point) const;

 private:
    std::array<ImageWidget, 12> _items;
    std::function<std::optional<PopupSubject>(int slot)> _itemSubject;
    Signal<int> _itemClicked;
};
