#include "SpellbookWidget.h"

#include "GUI/Toolkit/Gui.h"
#include "GUI/Toolkit/KeyLookup.h"

#include "Io/KeyboardActionMapping.h"

bool SpellbookWidget::keyPressEvent(const PlatformKeyEvent *event) {
    if (keyboardActionMapping->isBound(INPUT_ACTION_NEXT_CHAR, event->key)) {
        if (!event->isAutoRepeat)
            _turned.emit();
        return true;
    }
    return ListWidget::keyPressEvent(event) || // Left on the first spell and right on the last do nothing either.
           gui()->keyLookup()->isNavigationKey(NAVIGATION_LEFT, event->key) || gui()->keyLookup()->isNavigationKey(NAVIGATION_RIGHT, event->key);
}
