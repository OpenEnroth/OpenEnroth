#include "CommandHandler.h"

#include <cassert>
#include <vector>

static std::vector<CommandHandler *> &handlers() {
    static std::vector<CommandHandler *> result;
    return result;
}

static CommandHandler &currentHandler() {
    assert(!handlers().empty()); // Commands run only in the loops that run the input, and each installs a handler.
    return *handlers().back();
}

CommandHandlerScope::CommandHandlerScope(CommandHandler *handler) : _handler(handler) {
    assert(handler);
    handlers().push_back(handler);
}

CommandHandlerScope::~CommandHandlerScope() {
    assert(!handlers().empty() && handlers().back() == _handler);
    handlers().pop_back();
}

void escape() {
    currentHandler().handleEscape();
}

void quickSave() {
    currentHandler().handleQuickSave();
}

void quickLoad() {
    currentHandler().handleQuickLoad();
}
