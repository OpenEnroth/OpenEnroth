#pragma once

#include <string>

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/ItemEnumFunctions.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIWindow.h"

class GUIWindow_MessageScroll : public GUIWindow {
 public:
    explicit GUIWindow_MessageScroll(ItemId scroll_type) : GUIWindow(WINDOW_SCROLL) {
        assert(isMessageScroll(scroll_type));

        this->scroll_type = scroll_type;
    }
    virtual ~GUIWindow_MessageScroll() {}

    virtual void paint(Renderer *renderer) override;

    ItemId scroll_type = ITEM_NULL;
};

/**
 * @offset 0x467F48
 */
void CreateMsgScrollWindow(ItemId mscroll_id);
