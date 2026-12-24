#pragma once

#include <cstddef>
#include <vector>

#include "Library/Layout/StackLayout.h"

#include "Panel.h"

/**
 * Panel whose children are pages over the same rectangle, the last one on top. All shown pages are drawn and take
 * input, unless a page over them says otherwise.
 */
class StackPanel : public Panel {
 public:
    StackPanel();
    virtual ~StackPanel() override;

    /**
     * @param page                      Page to put on top. The pages under it still take input.
     * @param fit                       How the page takes the panel's rectangle.
     */
    void addPage(Widget *page, StackFit fit = STACK_FIT_FILL);

    /**
     * @param page                      Page to put on top. While it's shown, the pages under it take no input.
     * @param fit                       How the page takes the panel's rectangle.
     */
    void addModalPage(Widget *page, StackFit fit = STACK_FIT_FILL);

    /**
     * @param page                      One of the pages.
     * @param opaque                    Whether the page draws all of its rectangle, so that the pages under it aren't
     *                                  drawn while it's shown.
     */
    void setPageOpaque(const Widget *page, bool opaque);

    /**
     * @param page                      One of the pages.
     * @return                          Whether the page draws all of its rectangle, see `setPageOpaque()`.
     */
    [[nodiscard]] bool isPageOpaque(const Widget *page) const;

    [[nodiscard]] virtual bool blocksChild(const Widget *child) const override;
    [[nodiscard]] virtual bool coversChild(const Widget *child) const override;

 protected:
    virtual void childRemoved(size_t index) override;

 private:
    struct PageTraits {
        bool modal = false;
        bool opaque = false;
    };

    void addPage(Widget *page, StackFit fit, PageTraits traits);

    /**
     * @param page                      One of the pages.
     * @param trait                     Trait to look for.
     * @return                          Whether a shown page over the page has the trait.
     */
    [[nodiscard]] bool isUnderPageWith(const Widget *page, bool PageTraits::*trait) const;

    [[nodiscard]] size_t indexOf(const Widget *page) const;

 private:
    std::vector<PageTraits> _traits;
    StackLayout _stack;
};
