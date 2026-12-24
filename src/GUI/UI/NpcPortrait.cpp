#include "NpcPortrait.h"

#include <memory>
#include <utility>

#include "GUI/UI/UIGame.h"

NpcPortrait::NpcPortrait() {
    setBackgroundTransparentForMouseEvents(true);
    setFixedSize({71, 81});
    _button.setFixedSize({63, 73});
    addChild(&_frame, {0, 0});
    addChild(&_button, {4, 4});
}

NpcPortrait::~NpcPortrait() = default;

void NpcPortrait::setPortrait(std::shared_ptr<GraphicsImage> portrait, bool framed) {
    _frame.setImage(framed ? game_ui_evtnpc : nullptr);
    _button.setImage(std::move(portrait));
}
