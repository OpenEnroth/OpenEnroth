#pragma once

#include <memory>
#include <string_view>

#include "GUI/Toolkit/TextListWidget.h"

/**
 * The slots in the save or the load menu. The widget goes over that part of the menu's art.
 */
class SaveSlotListWidget : public TextListWidget {
 public:
    /**
     * @param idPrefix                  Ids of the buttons of the slots are the prefix, `_Slot` and the index of the
     *                                  slot, and the one of the scroll bar is the prefix and `_Scroll`.
     * @param menu                      The menu's art.
     * @param position                  Where the list goes in the art.
     */
    SaveSlotListWidget(std::string_view idPrefix, std::shared_ptr<GraphicsImage> menu, Pointi position);
    virtual ~SaveSlotListWidget() override;
};
