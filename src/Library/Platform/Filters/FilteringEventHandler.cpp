#include "FilteringEventHandler.h"

#include <ranges>

#include "Utility/ScopedRollback.h"

#include "PlatformEventFilter.h"

void FilteringEventHandler::event(const PlatformEvent *event) {
    ScopedRollback<bool> rollback(&_insideEvent, true); // A filter can send an event of its own.

    for (PlatformEventFilter *filter : _filters[event->type] | std::views::reverse)
        if (filter->event(event))
            return;
}

void FilteringEventHandler::installEventFilter(PlatformEventFilter *filter) {
    assert(!_insideEvent); // This can be properly supported, but right now it's not really needed.

    for (PlatformEventType eventType : filter->eventTypes())
        _filters[eventType].push_back(filter);
}

void FilteringEventHandler::removeEventFilter(PlatformEventFilter *filter) {
    assert(!_insideEvent); // This can be properly supported, but right now it's not really needed.

    for (PlatformEventType eventType : filter->eventTypes())
        std::erase(_filters[eventType], filter);
}
