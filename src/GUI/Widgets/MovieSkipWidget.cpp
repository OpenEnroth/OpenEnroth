#include "MovieSkipWidget.h"

bool MovieSkipWidget::keyPressEvent(const PlatformKeyEvent *event) {
    if (!event->isAutoRepeat)
        _skipped.emit();
    return true;
}

bool MovieSkipWidget::mousePressEvent(const PlatformMouseEvent *event) {
    _skipped.emit();
    return true;
}
