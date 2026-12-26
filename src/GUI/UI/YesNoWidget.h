#pragma once

#include <string_view>

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/GridWidget.h"

/**
 * Yes and No of a question in the right column, over its four buttons. They have the keys for yes and no.
 */
class YesNoWidget : public GridWidget {
 public:
    /**
     * @param idPrefix                  Ids of the buttons are the prefix and `_Yes` or `_No`.
     */
    explicit YesNoWidget(std::string_view idPrefix);
    virtual ~YesNoWidget() override;

    [[nodiscard]] Button *yes() {
        return &_yes;
    }

    [[nodiscard]] Button *no() {
        return &_no;
    }

 private:
    Button _yes;
    Button _no;
};
