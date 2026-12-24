#pragma once

#include <string>

#include "Engine/Objects/ItemEnums.h"

#include "GUI/UI/Popups/PopupBox.h"
#include "GUI/UI/Popups/PopupSource.h"

/**
 * Popup with a title and a text under it.
 */
class TextPopup : public PopupBox {
 public:
    static constexpr int DEFAULT_WIDTH = 384;

    /**
     * @param title                     Title of the popup.
     * @param text                      Text under it.
     * @param width                     Width of the popup in art pixels.
     * @param placement                 Where it opens.
     */
    TextPopup(std::string title, std::string text, int width = DEFAULT_WIDTH, PopupPlacement placement = POPUP_BELOW_MOUSE);
    virtual ~TextPopup() override;
};

/**
 * @param title                         Title of the popup.
 * @param text                          Text of the popup, which names the subject together with the title.
 * @return                              Subject with a `TextPopup`.
 */
[[nodiscard]] PopupSubject textSubject(std::string title, std::string text);

/**
 * @param hint                          Text of the popup, which names the subject too.
 * @param width                         Width of the popup in art pixels.
 * @param placement                     Where it opens.
 * @return                              Subject with a `ParchmentBox`.
 */
[[nodiscard]] PopupSubject hintSubject(std::string hint, int width, PopupPlacement placement);

/**
 * Opens a message scroll for reading, until a mouse button goes up.
 *
 * @param scroll                        The scroll.
 */
void showMessageScroll(ItemId scroll);
