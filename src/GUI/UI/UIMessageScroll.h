#pragma once

#include <string>

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/ItemEnumFunctions.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIWindow.h"

class GUIWindow_MessageScroll : public GUIWindow {
 public:
    GUIWindow_MessageScroll(Pointi position, Sizei dimensions, ItemId scroll_type, std::string_view hint = {}) :
        GUIWindow(WINDOW_SCROLL, position, dimensions, hint) {
        assert(isMessageScroll(scroll_type));

        this->scroll_type = scroll_type;
        CreateCharacterButtons();
    }
    virtual ~GUIWindow_MessageScroll() {}

    virtual void Update() override;

    [[nodiscard]] virtual bool drawsOverScreenBelow() const override {
        return true; // It shows while the mouse button that opened it is held, like the other popups.
    }

    ItemId scroll_type = ITEM_NULL;
};

/**
 * @offset 0x467F48
 */
void CreateMsgScrollWindow(ItemId mscroll_id);
