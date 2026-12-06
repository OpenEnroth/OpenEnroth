#include "LayoutBox.h"

#include <algorithm>
#include <cassert>

LayoutBox::~LayoutBox() {
    if (_parent)
        _parent->removeChild(this);
    for (LayoutBox *child : _children)
        child->_parent = nullptr;
}

void LayoutBox::removeChild(LayoutBox *child) {
    auto pos = std::ranges::find(_children, child);
    assert(pos != _children.end());

    childRemoved(pos - _children.begin());
    _children.erase(pos);
    child->_parent = nullptr;
    invalidate();
}

void LayoutBox::setVisible(bool visible) {
    if (_visible == visible)
        return;

    _visible = visible;
    invalidate();
}

bool LayoutBox::hasHeightForWidth() const {
    return false;
}

int LayoutBox::heightForWidth(int width) const {
    return sizeHint().h;
}

void LayoutBox::layout(const Recti &geometry) {
    assert(geometry.w >= 0 && geometry.h >= 0);

    bool resized = geometry.size() != _geometry.size();
    _geometry = geometry;
    if (!_dirty && !resized)
        return;

    _dirty = false;
    layoutChildren();
}

void LayoutBox::invalidate() {
    for (LayoutBox *box = this; box; box = box->_parent) {
        box->_dirty = true;
        box->_sizesValid = false;
    }
}

void LayoutBox::polish() {
    if (_dirty)
        layout(_geometry);
}

void LayoutBox::appendChild(LayoutBox *child) {
    assert(child && !child->_parent);
    for (LayoutBox *box = this; box; box = box->_parent)
        assert(box != child);

    child->_parent = this;
    _children.push_back(child);
    invalidate();
}

const LayoutBox::Sizes &LayoutBox::sizes() const {
    if (!_sizesValid) {
        _sizes = calculateSizes();
        _sizes.max.w = std::max(_sizes.max.w, _sizes.min.w);
        _sizes.max.h = std::max(_sizes.max.h, _sizes.min.h);
        _sizes.hint.w = std::clamp(_sizes.hint.w, _sizes.min.w, _sizes.max.w);
        _sizes.hint.h = std::clamp(_sizes.hint.h, _sizes.min.h, _sizes.max.h);
        _sizesValid = true;
    }
    return _sizes;
}
