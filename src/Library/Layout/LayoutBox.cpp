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

    size_t index = pos - _children.begin();
    _children.erase(pos);
    child->_parent = nullptr;
    childRemoved(index);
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
    assert(width >= 0);

    return std::clamp(calculateHeightForWidth(width), minSize().h, maxSize().h);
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

int LayoutBox::calculateHeightForWidth(int width) const {
    return minSize().h;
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
        assert(_sizes.min.w >= 0 && _sizes.min.h >= 0 && _sizes.max.w >= 0 && _sizes.max.h >= 0);

        _sizes.min.w = std::min(_sizes.min.w, MAX_LAYOUT_SIZE);
        _sizes.min.h = std::min(_sizes.min.h, MAX_LAYOUT_SIZE);
        _sizes.max.w = std::clamp(_sizes.max.w, _sizes.min.w, MAX_LAYOUT_SIZE);
        _sizes.max.h = std::clamp(_sizes.max.h, _sizes.min.h, MAX_LAYOUT_SIZE);
        _sizesValid = true;
    }
    return _sizes;
}
