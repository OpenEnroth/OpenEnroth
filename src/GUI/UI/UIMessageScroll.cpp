#include "UIMessageScroll.h"

#include <memory>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Tables/MessageScrollTable.h"
#include "Engine/Tables/ItemTable.h"

#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/PopupBox.h"
#include "GUI/UI/UIPopup.h"

void CreateMsgScrollWindow(ItemId mscroll_id) {
    if (!pGUIWindow_ScrollWindow && isMessageScroll(mscroll_id))
        pGUIWindow_ScrollWindow = std::make_unique<GUIWindow_MessageScroll>(Pointi(0, 0), render->GetRenderDimensions(), mscroll_id);
}

void GUIWindow_MessageScroll::paint(Renderer *renderer) {
    ItemId scroll = pGUIWindow_ScrollWindow->scroll_type;
    int createHeight = assets->pFontCreate->GetHeight();
    PopupBox box;
    box.addTitle(assets->pFontCreate.get(), {12, 12}, 444, colorTable.White, fmt::format("{::}{}\f00000", colorTable.PaleCanary.tag(), pItemTable->items[scroll].name));
    box.addText(assets->pFontSmallnum.get(), {13, 12 + createHeight - 3}, 439, colorTable.White, pMessageScrolls[scroll]);
    int height = assets->pFontSmallnum->CalcTextHeight(pMessageScrolls[scroll], 468, 0) + 2 * createHeight + 24;
    box.show(Recti(Pointi(1, 1) + GameUI_PopupOffset(), Sizei(468, height)));
}
