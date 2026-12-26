#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "Library/Geometry/Margins.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

#include "ArtScale.h"
#include "LayoutSize.h"

/**
 * Node of a layout tree. A layout reports how small and how large it can be. A parent layout reads that from its
 * children and gives each of them a rectangle inside itself.
 *
 * The rectangles are in screen pixels, and so is everything that a layout reports. The numbers that are set on a
 * layout, like a margin or a fixed size, are in art pixels, which `scale()` turns into screen pixels.
 *
 * Layouts don't own each other. Whoever creates a layout owns it, and a layout takes itself out of the tree when it's
 * destroyed.
 */
class Layout {
 public:
    Layout() = default;
    virtual ~Layout();

    Layout(const Layout &) = delete;
    Layout &operator=(const Layout &) = delete;

    [[nodiscard]] Layout *parent() const {
        return _parent;
    }

    /**
     * @return                          Child layouts, in the order they were added.
     */
    [[nodiscard]] std::span<Layout *const> children() const {
        return _children;
    }

    /**
     * Takes a child out of this layout, without destroying it.
     *
     * @param child                     Child to remove. Must be one of `children()`.
     */
    void removeChild(Layout *child);

    /**
     * @return                          Screen pixels that one art pixel takes.
     */
    [[nodiscard]] float scale() const {
        return _scale;
    }

    /**
     * Sets the scale of this layout and of every layout in it, shown or hidden. A layout that's added takes the scale
     * of its parent, so outside code only calls this for the root of a tree.
     *
     * @param scale                     Screen pixels that one art pixel takes, above zero.
     */
    void setScale(float scale);

    [[nodiscard]] bool isVisible() const {
        return _visible;
    }

    /**
     * Shows or hides this layout. A hidden layout takes no space in its parent, and its parent doesn't lay it out.
     *
     * @param visible                   Whether the layout should be visible.
     */
    void setVisible(bool visible);

    /**
     * @return                          Margins in art pixels.
     */
    [[nodiscard]] const Marginsi &margins() const {
        return _margins;
    }

    /**
     * Sets the space kept free along the edges of this layout. The sizes of the layout include it, and children are
     * laid out in `contentRect()`.
     *
     * @param margins                   Margins in art pixels, each of them from zero to `MAX_LAYOUT_SIZE`.
     */
    void setMargins(const Marginsi &margins);

    /**
     * @return                          `geometry()` without the margins, in the coordinates of this layout's children,
     *                                  that is relative to the top left corner of `geometry()`.
     */
    [[nodiscard]] Recti contentRect() const;

    /**
     * @return                          Smallest size this layout needs, the one that was set or else the one that
     *                                  follows from what's in the layout.
     */
    [[nodiscard]] Sizei minSize() const {
        return sizes().min;
    }

    /**
     * Sets the smallest size of this layout, with its margins, in place of the one that follows from what's in it. A
     * layout with height for width that has only one width still needs its height for that width, when that's more.
     *
     * @param size                      Size in art pixels, with -1 for a component that follows from what's in the
     *                                  layout.
     */
    void setMinSize(Sizei size);

    /**
     * @return                          Largest size this layout can take, never below `minSize()`. A component is
     *                                  `MAX_LAYOUT_SIZE` when there's no limit.
     */
    [[nodiscard]] Sizei maxSize() const {
        return sizes().max;
    }

    /**
     * Sets the largest size of this layout, with its margins, in place of the one that follows from what's in it. The
     * smallest size is cut to it too, unless that was set.
     *
     * @param size                      Size in art pixels, with -1 for a component that follows from what's in the
     *                                  layout.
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
     * @return                          Whether the height this layout needs depends on its width, as it does for
     *                                  wrapped text. When only one width is allowed, `minSize()` has the height for it.
     */
    [[nodiscard]] virtual bool hasHeightForWidth() const;

    /**
     * @param width                     Width to get the height for, zero or more.
     * @return                          Height this layout needs at the given width, never below the height of
     *                                  `minSize()`, and not above a height given to `setMaxSize()`. For a layout
     *                                  without height for width that's the height of `minSize()`.
     */
    [[nodiscard]] int heightForWidth(int width) const;

    /**
     * @return                          Rectangle this layout got in the last `layout()` call, in the coordinates of
     *                                  its parent. Empty before the first call.
     */
    [[nodiscard]] const Recti &geometry() const {
        return _geometry;
    }

    /**
     * @return                          Size in art pixels that `geometry()` shows. It's the smallest one that covers
     *                                  the rectangle, but within the limits of the size, so for a layout of a fixed
     *                                  size it's that one, however `geometry()` was rounded.
     */
    [[nodiscard]] Sizei artSize() const;

    /**
     * Places this layout, and then its visible children inside it. A parent layout calls this for its children, so
     * outside code only calls it for the root of a tree.
     *
     * @param geometry                  Rectangle for this layout, in the coordinates of its parent. It's taken as
     *                                  is, even when `minSize()` and `maxSize()` don't allow it.
     */
    void layout(const Recti &geometry);

    /**
     * @return                          Whether this layout or a layout inside it has changed since it was last laid
     *                                  out.
     */
    [[nodiscard]] bool isDirty() const {
        return _dirty;
    }

    /**
     * Marks this layout and every layout above it as changed. The setters of the layout classes call this themselves.
     * Outside code needs it when what a layout reports changes in another way, like the result of a height for width
     * function.
     */
    void invalidate();

 protected:
    struct Sizes {
        Sizei min;
        Sizei max;
    };

    /**
     * @return                          Sizes of what's inside the margins of this layout, as they follow from its
     *                                  settings and from its visible children. Neither can be negative. `max` can be
     *                                  below `min`, and both can be above `MAX_LAYOUT_SIZE`, the caller fixes that up.
     */
    [[nodiscard]] virtual Sizes calculateSizes() const = 0;

    /**
     * @param width                     Width inside the margins to get the height for, zero or more.
     * @return                          Height inside the margins that this layout needs at the given width. It can be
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
     * Adds a layout at the end of `children()`.
     *
     * @param child                     Layout to add. Must have no parent, and must not be this layout or a layout
     *                                  above it.
     */
    void appendChild(Layout *child);

    /**
     * @param art                       Length in art pixels, zero or more.
     * @return                          The length in screen pixels, `MAX_LAYOUT_SIZE` from a quarter of that length on.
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
    Layout *_parent = nullptr;
    std::vector<Layout *> _children;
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
