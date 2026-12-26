#include "NpcPortraitWidget.h"

#include <memory>
#include <utility>

#include "GUI/UI/GameScreen/GameUi.h"

NpcPortraitWidget::NpcPortraitWidget() {
    setBackgroundTransparentForMouseEvents(true);
    setFixedSize({71, 81});
    _button.setFixedSize({63, 73});
    addChild(&_frame, {0, 0});
    addChild(&_button, {4, 4});
}

NpcPortraitWidget::~NpcPortraitWidget() = default;

void NpcPortraitWidget::setPortrait(std::shared_ptr<GraphicsImage> portrait, bool framed) {
    _frame.setImage(framed ? game_ui_evtnpc : nullptr);
    _button.setImage(std::move(portrait));
}
