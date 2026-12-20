#pragma once

#include <functional>
#include <string>

#include "GUI/Widgets/Widget.h"

/**
 * Widget that only shows a status bar text while the mouse is over it.
 */
class HintArea : public Widget {
 public:
    /**
     * @param size                      Size of the area. Vanilla areas were closed intervals, a unit larger than their
     *                                  stated size.
     * @param hintFunction              Makes the text.
     */
    HintArea(Sizei size, std::function<std::string()> hintFunction);

    void setSize(Sizei size);
};
