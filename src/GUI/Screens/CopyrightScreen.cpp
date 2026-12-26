#include "CopyrightScreen.h"

#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"

#include "GUI/Toolkit/Label.h"
#include "GUI/Widgets/PaintingPlacement.h"

#include "Library/Color/ColorTable.h"

static constexpr Color ui_mainmenu_copyright_color = colorTable.White;

static constexpr Pointi POPUP_BOTTOM(8, 470); // Bottom left corner of the popup on the painting, in the painting's pixels.
static constexpr int POPUP_WIDTH = 624;
static constexpr int TEXT_MARGIN = 12; // Above and below the text, on top of the popup's own.

CopyrightScreen::CopyrightScreen() {
    showAsRootPage();
    _painting.setImage(assets->getIcon("mm6title.pcx"));

    Label *text = _popup.makeTitle(assets->pFontSmallnum.get(), ui_mainmenu_copyright_color, localization->str(LSTR_1999_THE_3DO_COMPANY_ALL_RIGHTS_RESERVED));
    for (int row : {0, 2})
        _popup.grid()->setRow(row, {.minSize = TEXT_MARGIN});
    _popup.setFixedWidth(POPUP_WIDTH);
    _popup.addChild(text, 1, 0);
    _overArt.addChild(&_popup, [this](Sizei popup, Sizei area) {
        return panelOverPainting(area, _painting.image()->size(), Recti(POPUP_BOTTOM - Pointi(0, popup.h), popup));
    });
    page()->addChild(&_painting, 0, 0);
    page()->addChild(&_overArt, 0, 0);
}

CopyrightScreen::~CopyrightScreen() = default;
