#include "TextPopup.h"

#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/MessageScrollTable.h"

#include "GUI/GUIFont.h"
#include "GUI/UiPresentation.h"
#include "GUI/UI/Popups/MessagePopup.h"
#include "GUI/UI/Popups/PopupFilter.h"

#include "Library/Color/ColorTable.h"

#include "Utility/String/Format.h"

//----- (004179BC) --------------------------------------------------------
TextPopup::TextPopup(std::string title, std::string text, int width, PopupPlacement placement) : Popup(placement) {
    setFixedWidth(width);
    addChild(makeTitle(assets->pFontCreate.get(), colorTable.PaleCanary, std::move(title)), 0, 0);
    addChild(makeText(assets->pFontSmallnum.get(), colorTable.White, std::move(text)), 1, 0);
}

TextPopup::~TextPopup() = default;

PopupSubject textSubject(std::string title, std::string text) {
    return {fmt::format("{}\n{}", title, text), [=] { return std::make_unique<TextPopup>(title, text); }}; // The text can depend on the active character.
}

PopupSubject hintSubject(std::string hint, int width, PopupPlacement placement) {
    return {hint, [=] {
        auto popup = std::make_unique<MessagePopup>(placement);
        popup->setText(hint, width);
        return popup;
    }};
}

void showMessageScroll(ItemId scroll) {
    popupFilter()->show(std::make_unique<TextPopup>(pItemTable->items[scroll].name, pMessageScrolls[scroll], 468, POPUP_OVER_VIEW));
}
