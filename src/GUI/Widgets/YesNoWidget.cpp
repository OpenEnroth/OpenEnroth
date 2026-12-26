#include "YesNoWidget.h"

#include <string_view>

#include "Io/InputEnums.h"

#include "Utility/String/Format.h"

#include "InterfaceArt.h"

YesNoWidget::YesNoWidget(std::string_view idPrefix) {
    grid()->setColumnSpacing(5);

    _no.setId(fmt::format("{}_No", idPrefix));
    _no.setActions({INPUT_ACTION_TRANSITION_NO});
    _no.setFixedSize({75, 33});
    _no.setImage(dialogue_ui_x_x_u, {0, 6});
    addChild(&_no, 0, 1); // Before Yes, so that a key for both says no.

    _yes.setId(fmt::format("{}_Yes", idPrefix));
    _yes.setActions({INPUT_ACTION_TRANSITION_YES, INPUT_ACTION_INTERACT});
    _yes.setFixedSize({75, 33});
    _yes.setImage(dialogue_ui_x_ok_u, {0, 6});
    addChild(&_yes, 0, 0);
}

YesNoWidget::~YesNoWidget() = default;
