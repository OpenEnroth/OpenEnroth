#include "LoadStep2State.h"

#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIPainting.h"
#include "GUI/UiPresentation.h"

FsmAction LoadStep2State::enter() {
    // TODO(Gerark) This specific value ENGINE_ESCAPE_ENABLED is checked only in UIPartyCreation.
    // So, this assignment might be removed after the Party Creation becomes part of the FSM
    engineFlags |= ENGINE_ESCAPE_ENABLED;

    _fullscreenTexture = assets->getIcon("mm6title.pcx");
    _isFirstPass = true;
    return FsmAction::none();
}

FsmAction LoadStep2State::update() {
    // Not exactly the best approach but still better than calling Begin/Present directly here
    // We resolve this state in 2 frames. The first pass is drawing the main bkg texture and the copyrights
    // The second pass perform the loading part.
    if (_isFirstPass) {
        // The painting fills the window like the main menu's, the copyright is at the interface scale where the
        // painting has it.
        updateFullScreenUiPresentation();
        const UiTransform &transform = render->uiTransform();
        PaintingPlacement placement = placePainting(_fullscreenTexture->size());
        if (placement.factor == 1.0f && transform.scale == 1.0f) {
            Pointi position((transform.size.w - _fullscreenTexture->width()) / 2, (transform.size.h - _fullscreenTexture->height()) / 2);
            render->DrawQuad2D(_fullscreenTexture, position);
        } else {
            render->DrawPainting(_fullscreenTexture, placement.rect);
        }
        _drawMM7CopyrightWindow(placement);
        _isFirstPass = false;
    } else {
        engine->SecondaryInitialization();
        FinalInitialization();
        //In case we want to test a slower loading
        //std::this_thread::sleep_for(std::chrono::seconds(1));
        return FsmAction::transition("done");
    }
    return FsmAction::none();
}

void LoadStep2State::exit() {
    assets->evict(std::move(_fullscreenTexture));
    _isFirstPass = false;
}

void LoadStep2State::_drawMM7CopyrightWindow(const PaintingPlacement &placement) {
    Recti window(8, 30, 624, 256);
    window.h = assets->pFontSmallnum->CalcTextHeight(localization->str(LSTR_1999_THE_3DO_COMPANY_ALL_RIGHTS_RESERVED), window.w, 24);
    window.h += 2 * assets->pFontSmallnum->GetHeight() + 24;
    window.y = 470 - window.h;
    window = Recti(panelOverPainting(placement, window, window.size()), window.size());
    GUIWindow::DrawMessageBox(window, "");

    window.w -= 28;
    window.x += 12;
    window.y += 12;
    window.h -= 12;
    GUIWindow::DrawTitleText(assets->pFontSmallnum.get(), 0, 12, ui_mainmenu_copyright_color, localization->str(LSTR_1999_THE_3DO_COMPANY_ALL_RIGHTS_RESERVED), 3, window);
}
