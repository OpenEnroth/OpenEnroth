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

void LayoutBox::setScale(float scale) {
    assert(scale > 0);

    if (_scale == scale)
        return;

    applyScale(scale);
    invalidate();
}

void LayoutBox::applyScale(float scale) {
    _scale = scale;
    _dirty = true;
    _sizesValid = false;
    for (LayoutBox *child : _children)
        child->applyScale(scale);
}

int LayoutBox::toPixels(int art) const {
    if (art >= MAX_LAYOUT_SIZE / 4)
        return MAX_LAYOUT_SIZE;
    return ArtScale{{}, _scale}.edge(art);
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

void LayoutBox::setMinSize(Sizei size) {
    assert(size.w >= -1 && size.h >= -1);

    if (_minLimit == size)
        return;

    _minLimit = size;
    invalidate();
}

void LayoutBox::setMaxSize(Sizei size) {
    assert(size.w >= -1 && size.h >= -1);

    if (_maxLimit == size)
        return;

    _maxLimit = size;
    invalidate();
}

Recti LayoutBox::contentRect() const {
    int left = toPixels(_margins.left);
    int top = toPixels(_margins.top);
    int w = std::max(0, _geometry.w - left - toPixels(_margins.right));
    int h = std::max(0, _geometry.h - top - toPixels(_margins.bottom));
    return Recti(left, top, w, h);
}

Sizei LayoutBox::artSize() const {
    ArtScale art{.factor = _scale};
    Sizei size = art.coveringSize(_geometry.size());
    Sizei min = art.coveringSize(minSize());
    Sizei max = art.coveringSize(maxSize());
    auto limit = [](int size, int min, int max, int minLimit, int maxLimit) {
        min = minLimit >= 0 ? minLimit : min; // Below a scale of 1, `min` can cover the same pixels with less art.
        max = maxLimit >= 0 ? maxLimit : max;
        return std::clamp(size, min, std::max(min, max));
    };
    return Sizei(limit(size.w, min.w, max.w, _minLimit.w, _maxLimit.w), limit(size.h, min.h, max.h, _minLimit.h, _maxLimit.h));
}

bool LayoutBox::hasHeightForWidth() const {
    return false;
}

int LayoutBox::heightForWidth(int width) const {
    assert(width >= 0);
    int height = std::max(unlimitedHeightForWidth(width), minSize().h);
    return _maxLimit.h >= 0 ? std::min(height, maxSize().h) : height;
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
    return minSize().h - toPixels(_margins.top) - toPixels(_margins.bottom);
}

void LayoutBox::appendChild(LayoutBox *child) {
    assert(child && !child->_parent);
    for (LayoutBox *box = this; box; box = box->_parent)
        assert(box != child);

    child->_parent = this;
    _children.push_back(child);
    child->applyScale(_scale);
    invalidate();
}

const LayoutBox::Sizes &LayoutBox::sizes() const {
    if (!_sizesValid) {
        Sizes content = calculateSizes();
        assert(content.min.w >= 0 && content.min.h >= 0 && content.max.w >= 0 && content.max.h >= 0);

        auto withMargins = [this](int size, int margin1, int margin2) {
            return static_cast<int>(std::min<int64_t>(int64_t(size) + toPixels(margin1) + toPixels(margin2), MAX_LAYOUT_SIZE));
        };
        auto applyLimits = [this](int *min, int *max, int minLimit, int maxLimit) {
            if (maxLimit >= 0) {
                *max = toPixels(maxLimit);
                *min = std::min(*min, *max);
            }
            if (minLimit >= 0)
                *min = toPixels(minLimit);
            *max = std::max(*min, *max);
        };
        _sizes.min.w = withMargins(content.min.w, _margins.left, _margins.right);
        _sizes.min.h = withMargins(content.min.h, _margins.top, _margins.bottom);
        _sizes.max.w = withMargins(content.max.w, _margins.left, _margins.right);
        _sizes.max.h = withMargins(content.max.h, _margins.top, _margins.bottom);
        applyLimits(&_sizes.min.w, &_sizes.max.w, _minLimit.w, _maxLimit.w);
        applyLimits(&_sizes.min.h, &_sizes.max.h, _minLimit.h, _maxLimit.h);
        if (_sizes.min.w == _sizes.max.w && hasHeightForWidth()) {
            int height = unlimitedHeightForWidth(_sizes.min.w);
            _sizes.min.h = std::max(_sizes.min.h, _maxLimit.h >= 0 ? std::min(height, _sizes.max.h) : height);
            _sizes.max.h = std::max(_sizes.min.h, _sizes.max.h);
        }
        _sizesValid = true;
    }
    return _sizes;
}

int LayoutBox::unlimitedHeightForWidth(int width) const {
    int contentWidth = std::max(0, width - toPixels(_margins.left) - toPixels(_margins.right));
    int64_t height = int64_t(calculateHeightForWidth(contentWidth)) + toPixels(_margins.top) + toPixels(_margins.bottom);
    return static_cast<int>(std::min<int64_t>(height, MAX_LAYOUT_SIZE));
}
