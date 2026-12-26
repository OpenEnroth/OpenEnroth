#include "RightColumnWidget.h"

#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Party.h"

#include "GUI/Toolkit/FrameArt.h"

#include "Utility/IndexedArray.h"

#include "InterfaceArt.h"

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

RightColumnWidget::RightColumnWidget() {
    for (ContainerWidget *container : std::initializer_list<ContainerWidget *>{&_opening, &_top, &_pages, &_bottom})
        container->setBackgroundTransparentForMouseEvents(true);
    for (CanvasWidget *canvas : {&_opening, &_top}) {
        canvas->setMinSize({172, 352});
        canvas->setMaxSize({172, MAX_LAYOUT_SIZE});
    }
    for (ComposedImageWidget *picture : {&_frame, &_bottomFrame})
        picture->setTransparentForMouseEvents(true);
    _tablet.setComposer([](Sizei size) {
        // Vanilla's tablet is 161 pixels wide and two pixels taller than the column's window.
        RgbaImage tablet = growHeight(assets->getIcon(tabletNames[pParty->alignment])->rgba(), size.h + 2, 16);
        RgbaImage result = RgbaImage::solid(Color(0, 0, 0, 0), size);
        pasteImage(&result, cropImage(tablet, {0, 0, 161, size.h}), {9, 0});
        return result;
    });
    _tablet.setVisible(false);
    _bottomFrame.setComposer([](Sizei size) { return cropImage(game_ui_right_panel_frame->rgba(), {0, 352, 172, 128}); });
    _bottomFrame.setFixedSize({172, 128});
    _frame.setComposer([this](Sizei size) { return composeFrame(size, _tablet.isVisible()); });
    _frame.setFixedWidth(172);
    _foodAndGold.setFont(assets->pFontSmallnum.get());
    _bottom.setFixedSize({172, 128});
    _bottom.addChild(&_foodAndGold, {0, 29});

    addChild(&_tablet, 0, 0);
    addChild(&_opening, 0, 0);
    addChild(&_frame, 0, 0);
    addChild(&_bottomFrame, 1, 0);
    addChild(&_minimapIcons, 0, 0);
    addChild(&_top, 0, 0);
    addChild(&_pages, 0, 0);
    addChild(&_bottom, 1, 0);
    grid()->setRow(0, {.stretch = 1});
}

RightColumnWidget::~RightColumnWidget() = default;

StackWidget *RightColumnWidget::showTablet() {
    _tablet.setVisible(true);
    return &_pages;
}
