#pragma once

#include "GUI/Widgets/ContainerWidget.h"

#include "Library/Layout/FloatingLayout.h"

/**
 * Container whose children lie over what's under it, each at the size it needs and where its function puts it, see
 * `FloatingLayout`.
 */
class FloatingWidget : public ContainerWidget {
 public:
    FloatingWidget();
    virtual ~FloatingWidget() override;

    /**
     * @param child                     Widget to add, on top of the others.
     * @param placer                    Function that places it, see `FloatingLayout::addChild()`.
     */
    void addChild(Widget *child, FloatingLayout::Placer placer);

 private:
    FloatingLayout _floating;
};
