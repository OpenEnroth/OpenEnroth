#include "LayoutBox.h"

#include <algorithm>
#include <cassert>
#include <cstdint>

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

void LayoutBox::setMargins(const Marginsi &margins) {
    assert(margins.left >= 0 && margins.top >= 0 && margins.right >= 0 && margins.bottom >= 0);
    assert(margins.left <= MAX_LAYOUT_SIZE && margins.top <= MAX_LAYOUT_SIZE);
    assert(margins.right <= MAX_LAYOUT_SIZE && margins.bottom <= MAX_LAYOUT_SIZE);

    if (_margins == margins)
        return;

    _margins = margins;
    invalidate();
}

Recti LayoutBox::contentRect() const {
    int w = std::max(0, _geometry.w - _margins.left - _margins.right);
    int h = std::max(0, _geometry.h - _margins.top - _margins.bottom);
    return Recti(_margins.left, _margins.top, w, h);
}

bool LayoutBox::hasHeightForWidth() const {
    return false;
}

int LayoutBox::heightForWidth(int width) const {
    assert(width >= 0);

    int contentWidth = std::max(0, width - _margins.left - _margins.right);
    int64_t height = int64_t(calculateHeightForWidth(contentWidth)) + _margins.top + _margins.bottom;
    return static_cast<int>(std::clamp<int64_t>(height, minSize().h, maxSize().h));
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
    return minSize().h - _margins.top - _margins.bottom;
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
        Sizes content = calculateSizes();
        assert(content.min.w >= 0 && content.min.h >= 0 && content.max.w >= 0 && content.max.h >= 0);

        auto withMargins = [](int size, int margin1, int margin2) {
            return static_cast<int>(std::min<int64_t>(int64_t(size) + margin1 + margin2, MAX_LAYOUT_SIZE));
        };
        _sizes.min.w = withMargins(content.min.w, _margins.left, _margins.right);
        _sizes.min.h = withMargins(content.min.h, _margins.top, _margins.bottom);
        _sizes.max.w = std::max(withMargins(content.max.w, _margins.left, _margins.right), _sizes.min.w);
        _sizes.max.h = std::max(withMargins(content.max.h, _margins.top, _margins.bottom), _sizes.min.h);
        _sizesValid = true;
    }
    return _sizes;
}
