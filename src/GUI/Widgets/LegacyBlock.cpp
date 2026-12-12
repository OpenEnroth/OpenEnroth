#include "LegacyBlock.h"

#include <utility>

#include "Engine/Graphics/Renderer/Renderer.h"

LegacyBlock::LegacyBlock(const Recti &legacyRect, DrawFunction draw) : _draw(std::move(draw)) {
    setLegacyRect(legacyRect);
}

void LegacyBlock::setLegacyRect(const Recti &legacyRect) {
    _legacyRect = legacyRect;
    box().setMinSize(legacyRect.size());
    box().setMaxSize(legacyRect.size());
}

Pointi LegacyBlock::offset() const {
    return rect().topLeft() - _legacyRect.topLeft();
}

void LegacyBlock::withOffset(const DrawFunction &function) const {
    Pointi savedOffset = render->uiOffset();
    render->setUiOffset(offset());
    function();
    render->setUiOffset(savedOffset);
}

void LegacyBlock::paint() {
    if (_draw)
        withOffset(_draw);
}
