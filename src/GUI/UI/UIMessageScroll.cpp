#include "UIMessageScroll.h"

#include <memory>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Tables/MessageScrollTable.h"
#include "Engine/Tables/ItemTable.h"

#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/UIGameScreen.h"

void CreateMsgScrollWindow(ItemId mscroll_id) {
    if (!pGUIWindow_ScrollWindow && isMessageScroll(mscroll_id))
        pGUIWindow_ScrollWindow = std::make_unique<GUIWindow_MessageScroll>(Pointi(0, 0), render->GetRenderDimensions(), mscroll_id, "");
}

void GUIWindow_MessageScroll::Update() {
    GUIWindow_MessageScroll &a1 = *pGUIWindow_ScrollWindow;
    a1.sHint.clear();
    Pointi offset = GameUI_PopupOffset();
    a1.frameRect.x = 1 + offset.x;
    a1.frameRect.y = 1 + offset.y;
    a1.frameRect.w = 468;
    int textHeight = assets->pFontSmallnum->CalcTextHeight(pMessageScrolls[pGUIWindow_ScrollWindow->scroll_type], a1.frameRect.w, 0);
    unsigned int v0 = textHeight + 2 * (unsigned char)assets->pFontCreate->GetHeight() + 24;
    a1.frameRect.h = v0;
    int bottom = render->GetRenderDimensions().h - 1;
    if ((v0 + a1.frameRect.y) > bottom) {
        v0 = bottom - a1.frameRect.y;
        a1.frameRect.h = bottom - a1.frameRect.y;
    }
    GUIWindow::DrawMessageBox(a1.frameRect, a1.sHint);
    a1.frameRect.x += 12;
    a1.frameRect.w -= 28;
    a1.frameRect.y += 12;
    a1.frameRect.h -= 12;

    const std::string &name = pItemTable->items[pGUIWindow_ScrollWindow->scroll_type].name;

    DrawTitleText(assets->pFontCreate.get(), 0, 0, colorTable.White, fmt::format("{::}{}\f00000\n", colorTable.PaleCanary.tag(), name), 3, a1.frameRect);
    DrawText(assets->pFontSmallnum.get(), {1, assets->pFontCreate->GetHeight() - 3}, colorTable.White, pMessageScrolls[pGUIWindow_ScrollWindow->scroll_type], a1.frameRect);
}
