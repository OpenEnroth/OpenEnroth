#pragma once

/**
 * What Escape, quick save and quick load do in the loop that runs the frame's input. A loop installs its handler with
 * `CommandHandlerScope` while it runs the input, and `escape()`, `quickSave()` and `quickLoad()` call the handler
 * installed last. A command that a loop ignores does nothing.
 */
class CommandHandler {
 public:
    virtual void handleEscape() {}
    virtual void handleQuickSave() {}
    virtual void handleQuickLoad() {}

 protected:
    ~CommandHandler() = default;
};

/**
 * Installs a command handler over the one installed before, until the scope ends.
 */
class CommandHandlerScope {
 public:
    /**
     * @param handler                   Handler of the loop that runs the input in the scope.
     */
    explicit CommandHandlerScope(CommandHandler *handler);
    ~CommandHandlerScope();

    CommandHandlerScope(const CommandHandlerScope &) = delete;
    CommandHandlerScope &operator=(const CommandHandlerScope &) = delete;

 private:
    CommandHandler *_handler = nullptr;
};

/**
 * Calls `handleEscape()` of the handler installed last. It's the command of the Escape key and of the buttons that
 * close what's shown.
 */
void escape();

/**
 * Calls `handleQuickSave()` of the handler installed last, for the quick save key.
 */
void quickSave();

/**
 * Calls `handleQuickLoad()` of the handler installed last, for the quick load key.
 */
void quickLoad();
