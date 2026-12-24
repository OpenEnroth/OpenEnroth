#pragma once

#include <vector>

class Widget;

/**
 * Keeps the mouse from widgets that belong to another screen, for as long as the object lives. The mouse goes through
 * them and the widgets in them, while their shortcuts still act. Blocks of the same widget count, so it takes the mouse
 * again when the last one is gone.
 */
class MouseBlock {
 public:
    /**
     * @param widgets                   Widgets to keep the mouse from. They have to outlive the object.
     */
    explicit MouseBlock(std::vector<Widget *> widgets);
    ~MouseBlock();

    MouseBlock(const MouseBlock &) = delete;
    MouseBlock &operator=(const MouseBlock &) = delete;

 private:
    std::vector<Widget *> _widgets;
};
