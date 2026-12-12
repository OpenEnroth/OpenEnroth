#include "Widget.h"

Widget::Widget() {
    _box.setData(this);
}

Recti Widget::rect() const {
    return rootGeometry(&_box);
}

bool Widget::isVisible() const {
    for (const LayoutBox *box = &_box; box; box = box->parent())
        if (!box->isVisible())
            return false;
    return true;
}

Recti rootGeometry(const LayoutBox *box) {
    Recti result = box->geometry();
    for (const LayoutBox *parent = box->parent(); parent; parent = parent->parent()) {
        result.x += parent->geometry().x;
        result.y += parent->geometry().y;
    }
    return result;
}
