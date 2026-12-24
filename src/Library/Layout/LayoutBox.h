#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "Library/Geometry/Margins.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

#include "ArtScale.h"

/**
 * Width or height that a box reports as its maximum when it can grow without limit. No box reports a size above it.
 * It's far enough below the largest `int` that a hundred of them add up without overflowing.
 */
inline constexpr int MAX_LAYOUT_SIZE = 1 << 24;

/**
 * Node of a layout tree. A box reports how small and how large it can be. A parent box reads that from its children
 * and gives each of them a rectangle inside itself.
 *
 * The rectangles are in screen pixels, and so is everything that a box reports. The numbers that are set on a box, like
 * a margin or a fixed size, are in art pixels, which `scale()` turns into screen pixels.
 *
 * Boxes don't own each other. Whoever creates a box owns it, and a box takes itself out of the tree when it's
 * destroyed.
 */
class LayoutBox {
 public:
    LayoutBox() = default;
    virtual ~LayoutBox();

    LayoutBox(const LayoutBox &) = delete;
    LayoutBox &operator=(const LayoutBox &) = delete;

    [[nodiscard]] LayoutBox *parent() const {
        return _parent;
    }

    /**
     * @return                          Child boxes, in the order they were added.
     */
    [[nodiscard]] std::span<LayoutBox *const> children() const {
        return _children;
    }

    /**
     * Takes a child out of this box, without destroying it.
     *
     * @param child                     Child to remove. Must be one of `children()`.
     */
    void removeChild(LayoutBox *child);

    /**
     * @return                          Screen pixels that one art pixel takes.
     */
    [[nodiscard]] float scale() const {
        return _scale;
    }

    /**
     * Sets the scale of this box and of every box in it, shown or hidden. A box that's added takes the scale of its
     * parent, so outside code only calls this for the root of a tree.
     *
     * @param scale                     Screen pixels that one art pixel takes, above zero.
     */
    void setScale(float scale);

    [[nodiscard]] bool isVisible() const {
        return _visible;
    }

    /**
     * Shows or hides this box. A hidden box takes no space in its parent, and its parent doesn't lay it out.
     *
     * @param visible                   Whether the box should be visible.
     */
    void setVisible(bool visible);

    /**
     * @return                          Margins in art pixels.
     */
    [[nodiscard]] const Marginsi &margins() const {
        return _margins;
    }

    /**
     * Sets the space kept free along the edges of this box. The sizes of the box include it, and children are laid
     * out in `contentRect()`.
     *
     * @param margins                   Margins in art pixels, each of them from zero to `MAX_LAYOUT_SIZE`.
     */
    void setMargins(const Marginsi &margins);

    /**
     * @return                          `geometry()` without the margins, in the coordinates of this box's children,
     *                                  that is relative to the top left corner of `geometry()`.
     */
    [[nodiscard]] Recti contentRect() const;

    /**
     * @return                          Smallest size this box needs, the one that was set or else the one that follows
     *                                  from what's in the box.
     */
    [[nodiscard]] Sizei minSize() const {
        return sizes().min;
    }

    /**
     * Sets the smallest size of this box, with its margins, in place of the one that follows from what's in it. A box
     * with height for width that has only one width still needs its height for that width, when that's more.
     *
     * @param size                      Size in art pixels, with -1 for a component that follows from what's in the box.
     */
    void setMinSize(Sizei size);

    /**
     * @return                          Largest size this box can take, never below `minSize()`. A component is
     *                                  `MAX_LAYOUT_SIZE` when there's no limit.
     */
    [[nodiscard]] Sizei maxSize() const {
        return sizes().max;
    }

    /**
     * Sets the largest size of this box, with its margins, in place of the one that follows from what's in it. The
     * smallest size is cut to it too, unless that was set.
     *
     * @param size                      Size in art pixels, with -1 for a component that follows from what's in the box.
     */
    void setMaxSize(Sizei size);

    void setFixedSize(Sizei size) {
        setMinSize(size);
        setMaxSize(size);
    }

    void setFixedWidth(int width) {
        setMinSize({width, _minLimit.h});
        setMaxSize({width, _maxLimit.h});
    }

    void setFixedHeight(int height) {
        setMinSize({_minLimit.w, height});
        setMaxSize({_maxLimit.w, height});
    }

    /**
     * @return                          Whether the height this box needs depends on its width, as it does for
     *                                  wrapped text. When only one width is allowed, `minSize()` has the height for it.
     */
    [[nodiscard]] virtual bool hasHeightForWidth() const;

    /**
     * @param width                     Width to get the height for, zero or more.
     * @return                          Height this box needs at the given width, never below the height of `minSize()`,
     *                                  and not above a height given to `setMaxSize()`. For a box without height for
     *                                  width that's the height of `minSize()`.
     */
    [[nodiscard]] int heightForWidth(int width) const;

    /**
     * @return                          Rectangle this box got in the last `layout()` call, in the coordinates of
     *                                  its parent. Empty before the first call.
     */
    [[nodiscard]] const Recti &geometry() const {
        return _geometry;
    }

    /**
     * @return                          Size in art pixels that `geometry()` shows. It's the smallest one that covers the
     *                                  rectangle, but within the limits of the size, so for a box of a fixed size it's
     *                                  that one, however `geometry()` was rounded.
     */
    [[nodiscard]] Sizei artSize() const;

    /**
     * Places this box, and then its visible children inside it. A parent box calls this for its children, so
     * outside code only calls it for the root of a tree.
     *
     * @param geometry                  Rectangle for this box, in the coordinates of its parent. It's taken as
     *                                  is, even when `minSize()` and `maxSize()` don't allow it.
     */
    void layout(const Recti &geometry);

    /**
     * @return                          Whether this box or a box inside it has changed since it was last laid
     *                                  out.
     */
    [[nodiscard]] bool isDirty() const {
        return _dirty;
    }

    /**
     * Marks this box and every box above it as changed. The setters of the box classes call this themselves.
     * Outside code needs it when what a box reports changes in another way, like the result of a height for width
     * function.
     */
    void invalidate();

    /**
     * Lays this box out again in its current geometry if it's dirty. This is for the root of a tree.
     */
    void polish();

 protected:
    struct Sizes {
        Sizei min;
        Sizei max;
    };

    /**
     * @return                          Sizes of what's inside the margins of this box, as they follow from its
     *                                  settings and from its visible children. Neither can be negative. `max` can be
     *                                  below `min`, and both can be above `MAX_LAYOUT_SIZE`, the caller fixes that up.
     */
    [[nodiscard]] virtual Sizes calculateSizes() const = 0;

    /**
     * @param width                     Width inside the margins to get the height for, zero or more.
     * @return                          Height inside the margins that this box needs at the given width. It can be
     *                                  outside what `minSize()` and `maxSize()` allow, the caller fixes that up.
     */
    [[nodiscard]] virtual int calculateHeightForWidth(int width) const;

    /**
     * Gives every visible child its rectangle inside `contentRect()` by calling `layout()` on it.
     */
    virtual void layoutChildren() {}

    /**
     * Lets a derived class drop what it stores for a child. `removeChild()` calls this once the child is out of
     * `children()`. That can be from the destructor of the child, so a layout that owns children as members has to
     * declare them after the data that this function touches.
     *
     * @param index                     Index that the child had in `children()`.
     */
    virtual void childRemoved(size_t index) {}

    /**
     * Adds a box at the end of `children()`.
     *
     * @param child                     Box to add. Must have no parent, and must not be this box or a box above
     *                                  it.
     */
    void appendChild(LayoutBox *child);

    /**
     * @param art                       Length in art pixels, zero or more.
     * @return                          The length in screen pixels, `MAX_LAYOUT_SIZE` for that length and above.
     */
    [[nodiscard]] int toPixels(int art) const;

    [[nodiscard]] Sizei toPixels(Sizei art) const {
        return Sizei(toPixels(art.w), toPixels(art.h));
    }

    /**
     * @return                          Where art with its corner at the corner of `contentRect()` goes.
     */
    [[nodiscard]] ArtScale contentArt() const {
        return {contentRect().topLeft(), _scale};
    }

 private:
    void applyScale(float scale);

    [[nodiscard]] const Sizes &sizes() const;

    /**
     * @param width                     Width to get the height for, with the margins.
     * @return                          Height with the margins, not cut to any limits.
     */
    [[nodiscard]] int unlimitedHeightForWidth(int width) const;

 private:
    LayoutBox *_parent = nullptr;
    std::vector<LayoutBox *> _children;
    float _scale = 1.0f;
    Sizei _minLimit = {-1, -1}; // In art pixels as set, -1 for a component that wasn't.
    Sizei _maxLimit = {-1, -1};
    Marginsi _margins;
    bool _visible = true;
    bool _dirty = true;
    Recti _geometry;
    mutable Sizes _sizes;
    mutable bool _sizesValid = false;
};
