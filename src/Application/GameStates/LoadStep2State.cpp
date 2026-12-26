#include "LoadStep2State.h"

#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Popup.h"
#include "GUI/Widgets/PaintingPlacement.h"
#include "GUI/Toolkit/FloatingWidget.h"

static constexpr Pointi POPUP_BOTTOM(8, 470); // Bottom left corner of the popup on the painting, in the painting's pixels.
static constexpr int POPUP_WIDTH = 624;
static constexpr int TEXT_MARGIN = 12; // Above and below the text, on top of the box's own.

/**
 * Screen with the main menu's painting and the copyright over it.
 */
class CopyrightScreen : public Screen {
 public:
    CopyrightScreen() {
        showAsRootPage();
        _painting = assets->getIcon("mm6title.pcx");

        Label *text = _popup.makeTitle(assets->pFontSmallnum.get(), ui_mainmenu_copyright_color, localization->str(LSTR_1999_THE_3DO_COMPANY_ALL_RIGHTS_RESERVED));
        for (int row : {0, 2})
            _popup.grid()->setRow(row, {.minSize = TEXT_MARGIN});
        _popup.setFixedWidth(POPUP_WIDTH);
        _popup.addChild(text, 1, 0);
        _overArt.addChild(&_popup, [this](Sizei popup, Sizei area) {
            return panelOverPainting(area, _painting->size(), Recti(POPUP_BOTTOM - Pointi(0, popup.h), popup));
        });
        page()->addChild(&_overArt, 0, 0);
    }

    virtual ~CopyrightScreen() {
        assets->evict(std::move(_painting));
    }

    virtual void paint(Renderer *renderer) override {
        renderer->DrawPainting(_painting, placePainting(page()->rect(), _painting->size()).rect);
    }

 private:
    std::shared_ptr<GraphicsImage> _painting;
    FloatingWidget _overArt;
    Popup _popup;
};

FsmAction LoadStep2State::enter() {
    _screen = std::make_unique<CopyrightScreen>();
    _isFirstPass = true;
    return FsmAction::none();
}

FsmAction LoadStep2State::update() {
    // Loading takes a while, so the copyright screen is painted once before it.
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
    _screen.reset();
    _isFirstPass = false;
}
