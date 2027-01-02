#include "HirelingsWidget.h"

#include "Engine/Graphics/Image.h"
#include "Engine/Party.h"

#include "GUI/Toolkit/WheelNotches.h"

#include "InterfaceArt.h"
#include "PressSound.h"

HirelingsWidget::HirelingsWidget() {
    setFixedSize({172, 74});
    addChild(&_buttons[0], {23, 0});
    addChild(&_buttons[1], {93, 0});
    addChild(&_left, {1, 29});
    addChild(&_right, {158, 29});
    _left.setId("Game_HirelingsLeft");
    _right.setId("Game_HirelingsRight");
    _left.clicked().connect(this, &HirelingsWidget::scrollLeft);
    _right.clicked().connect(this, &HirelingsWidget::scrollRight);
    for (Button *arrow : {&_left, &_right})
        addPressSound(arrow);
}

HirelingsWidget::~HirelingsWidget() = default;

void HirelingsWidget::applySkin() {
    _left.setFixedSize(ui_btn_npc_left->size());
    _left.setPressedImage(ui_btn_npc_left, {0, 1}); // The pressed arrows sit lower than the buttons.
    _right.setFixedSize(ui_btn_npc_right->size());
    _right.setPressedImage(ui_btn_npc_right, {0, pParty->alignment == PartyAlignment_Evil ? 3 : 1});
}

bool HirelingsWidget::wheelEvent(const PlatformWheelEvent *event) {
    forEachNotch(event, [this] { scrollLeft(); }, [this] { scrollRight(); });
    return true;
}

void HirelingsWidget::scrollLeft() {
    if (pParty->hirelingScrollPosition > 0)
        --pParty->hirelingScrollPosition;
}

void HirelingsWidget::scrollRight() {
    int maxScrollPosition = (!pParty->pHirelings[0].name.empty()) +
                            (!pParty->pHirelings[1].name.empty()) +
                            (uint8_t)pParty->cNonHireFollowers - 2;
    if (pParty->hirelingScrollPosition < maxScrollPosition)
        ++pParty->hirelingScrollPosition;
}
