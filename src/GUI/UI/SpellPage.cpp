#include "SpellPage.h"

#include <algorithm>

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"

bool SpellPage::keyPressEvent(const WidgetKeyEvent &event) {
    if (event.isAutoRepeat || !shortcutOverrideEvent(event))
        return false;
    CanvasPanel::keyPressEvent(event);
    static_cast<Button *>(Gui::containing(this)->focusWidget())->click();
    return true;
}

bool SpellPage::shortcutOverrideEvent(const WidgetKeyEvent &event) {
    bool arrow = event.matches(INPUT_ACTION_DIALOG_LEFT) || event.matches(INPUT_ACTION_DIALOG_RIGHT) ||
                 event.matches(INPUT_ACTION_DIALOG_UP) || event.matches(INPUT_ACTION_DIALOG_DOWN);
    return arrow && std::ranges::any_of(children(), &Widget::hasFocus);
}
