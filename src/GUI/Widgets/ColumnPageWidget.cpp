#include "ColumnPageWidget.h"

#include <memory>
#include <utility>

#include "Engine/AssetsManager.h"

#include "Library/Color/ColorTable.h"

static constexpr int SIDE_MARGIN = 16; // Vanilla's text box is in the middle of the tablet.
static constexpr int TITLE_BOTTOM = 37; // Room for two lines.
static constexpr int BOTTOM_MARGIN = 22; // Puts topics at 640x480 where vanilla has them.
static constexpr int CONTENT_TOP = 10; // Space over the content, as over vanilla's topics.

ColumnPageWidget::ColumnPageWidget() {
    grid()->setMargins({SIDE_MARGIN, 0, 172 - SIDE_MARGIN - 144, BOTTOM_MARGIN});
    grid()->setColumn(0, {.stretch = 1});
    grid()->setRow(0, {.minSize = TITLE_BOTTOM, .maxSize = TITLE_BOTTOM});
    grid()->setRow(3, {.stretch = 1});

    for (Label *label : {&_title, &_name}) {
        label->setFont(assets->pFontCreate.get());
        label->setWordWrap(true);
        label->setAlignment(LABEL_ALIGN_CENTER);
    }
    _title.setColor(colorTable.White);
    _name.setColor(colorTable.EasternBlue);
    _portrait.button()->setEnabled(false);
    _portrait.setVisible(false);
    _content.setBackgroundTransparentForMouseEvents(true);
    _content.grid()->setMargins({0, CONTENT_TOP, 0, 0});
    _content.grid()->setRow(0, {.stretch = 1});
    _content.grid()->setColumn(0, {.stretch = 1});

    _title.layout()->setMargins({6, 4, 6, 0});
    addChild(&_title, 0, 0);
    addChild(&_portrait, 1, 0);
    setAlignment(&_portrait, CELL_CENTER, CELL_START);
    addChild(&_name, 2, 0);
    addChild(&_content, 3, 0);
}

ColumnPageWidget::~ColumnPageWidget() = default;

void ColumnPageWidget::setPortrait(std::shared_ptr<GraphicsImage> portrait, bool framed) {
    _portrait.setPortrait(std::move(portrait), framed);
    _portrait.setVisible(true);
}
