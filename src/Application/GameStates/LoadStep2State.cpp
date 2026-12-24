#include "LoadStep2State.h"

#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/PopupBox.h"
#include "GUI/UI/UIPainting.h"

/**
 * Window with the main menu's painting and the copyright over it.
 */
class CopyrightWindow : public GUIWindow {
 public:
    CopyrightWindow() : GUIWindow(WINDOW_COPYRIGHT, {0, 0}, render->GetRenderDimensions()) {
        _painting = assets->getIcon("mm6title.pcx");
    }

    virtual ~CopyrightWindow() {
        assets->evict(std::move(_painting));
    }

    virtual void paint(Renderer *renderer) override {
        PaintingPlacement placement = placePainting(render->uiTransform(), _painting->size());
        render->DrawPainting(_painting, placement.rect);

        std::string text = localization->str(LSTR_1999_THE_3DO_COMPANY_ALL_RIGHTS_RESERVED);
        Recti area(8, 30, 624, 256);
        area.h = assets->pFontSmallnum->CalcTextHeight(text, area.w, 24) + 2 * assets->pFontSmallnum->GetHeight() + 24;
        area.y = 470 - area.h;
        PopupBox box;
        box.addTitle(assets->pFontSmallnum.get(), {12, 24}, area.w - 24, ui_mainmenu_copyright_color, std::move(text));
        box.show(Recti(panelOverPainting(render->uiTransform(), placement, area), area.size()));
    }

 private:
    std::shared_ptr<GraphicsImage> _painting;
};

FsmAction LoadStep2State::enter() {
    // TODO(Gerark) This specific value ENGINE_ESCAPE_ENABLED is checked only in UIPartyCreation.
    // So, this assignment might be removed after the Party Creation becomes part of the FSM
    engineFlags |= ENGINE_ESCAPE_ENABLED;

    _window = std::make_unique<CopyrightWindow>();
    _isFirstPass = true;
    return FsmAction::none();
}

FsmAction LoadStep2State::update() {
    // Loading takes a while, so the window is painted once before it.
    if (_isFirstPass) {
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
    _window.reset();
    _isFirstPass = false;
}
