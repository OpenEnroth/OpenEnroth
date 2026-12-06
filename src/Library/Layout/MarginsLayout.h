#pragma once

#include "Library/Geometry/Margins.h"

#include "LayoutBox.h"

/**
 * Layout that holds one child and keeps a margin around it. Its sizes are the sizes of the child plus the margins.
 * Without a visible child it's as large as the margins alone, and can grow without limit.
 */
class MarginsLayout : public LayoutBox {
 public:
    [[nodiscard]] const Marginsi &margins() const {
        return _margins;
    }

    void setMargins(const Marginsi &margins);

    /**
     * @return                          Child of this layout, or null if there's none.
     */
    [[nodiscard]] LayoutBox *child() const;

    /**
     * @param child                     Box to put into this layout, in place of the child it has now. Must have
     *                                  no parent. Null leaves the layout without a child.
     */
    void setChild(LayoutBox *child);

    [[nodiscard]] virtual bool hasHeightForWidth() const override;

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    [[nodiscard]] virtual int calculateHeightForWidth(int width) const override;
    virtual void layoutChildren() override;

 private:
    [[nodiscard]] LayoutBox *visibleChild() const;

 private:
    Marginsi _margins;
};
