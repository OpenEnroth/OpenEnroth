#include "MouseBlock.h"

#include <utility>
#include <vector>

#include "Widget.h"

MouseBlock::MouseBlock(std::vector<Widget *> widgets) : _widgets(std::move(widgets)) {
    for (Widget *widget : _widgets)
        widget->_mouseBlocks++;
}

MouseBlock::~MouseBlock() {
    for (Widget *widget : _widgets)
        widget->_mouseBlocks--;
}
