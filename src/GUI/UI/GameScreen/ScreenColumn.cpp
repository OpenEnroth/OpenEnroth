#include "ScreenColumn.h"

#include <algorithm>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Party.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/FrameArt.h"

#include "Utility/IndexedArray.h"

static const IndexedArray<std::string, PartyAlignment_Good, PartyAlignment_Evil> tabletNames = {
    {PartyAlignment_Good, "evt02-b"},
    {PartyAlignment_Neutral, "evt02"},
    {PartyAlignment_Evil, "evt02-c"}
};

RgbaImage flagstones(int height) {
    return growHeight(cropImage(game_ui_right_panel_frame->rgba(), {0, 418, 172, 60}), height, 8);
}

/**
 * @param size                          Size of the right column above its bottom panel.
 * @param tablet                        Whether the frame's window fills it, for a dialogue tablet. Otherwise flagstones
 *                                      fill what vanilla's column doesn't have.
 * @return                              The paperdoll's frame for the column, with a transparent window.
 */
static RgbaImage composeFrame(Sizei size, bool tablet) {
    RgbaImage frame = cropImage(game_ui_right_panel_frame->rgba(), {0, 0, 172, 352});
    if (tablet || size.h <= frame.height())
        return growHeight(frame, size.h, 16);
    RgbaImage result = RgbaImage::solid(Color(), size);
    pasteImage(&result, frame, {0, 0});
    pasteImage(&result, flagstones(size.h - frame.height()), {0, frame.height()});
    return result;
}

ScreenColumn::ScreenColumn() {
    for (CanvasPanel *panel : {&_window, &_top, &_body, &_bottom})
        panel->setBackgroundTransparentForMouseEvents(true);
    for (CanvasPanel *panel : {&_window, &_top}) {
        panel->setMinSize({172, 352});
        panel->setMaxSize({172, MAX_LAYOUT_SIZE});
    }
    for (ComposedPicture *picture : {&_frame, &_bottomFrame})
        picture->setTransparentForMouseEvents(true);
    _tablet.setComposer([](Sizei size) {
        return growHeight(assets->getIcon(tabletNames[pParty->alignment])->rgba(), size.h, 16);
    });
    _bottomFrame.setComposer([](Sizei size) { return cropImage(game_ui_right_panel_frame->rgba(), Recti({0, 352}, size)); });
    _bottomFrame.setFixedSize({172, 128});
    _frame.setComposer([this](Sizei size) { return composeFrame(size, _tablet.parent()); });
    _frame.setFixedWidth(172);
    _body.setFixedSize({172, 352});
    _top.addChild(&_body, {0, 0});
    _counters.setFont(assets->pFontSmallnum.get());
    _bottom.setFixedSize({172, 128});
    _bottom.addChild(&_counters, {0, 29});

    addChild(&_window, 0, 0);
    addChild(&_frame, 0, 0);
    addChild(&_bottomFrame, 1, 0);
    addChild(&_minimapIcons, 0, 0);
    addChild(&_top, 0, 0);
    addChild(&_bottom, 1, 0);
    grid()->setRow(0, {.stretch = 1});
}

ScreenColumn::~ScreenColumn() = default;

void ScreenColumn::showTablet() {
    _window.addChild(&_tablet, {9, 0});
}

void ScreenColumn::fit(int topHeight) {
    _tablet.setFixedSize({161, topHeight + 2}); // Vanilla's tablet is two pixels taller than the column's window.
    _top.moveChild(&_body, {0, std::max(0, (topHeight - 352) / 2)});
}
