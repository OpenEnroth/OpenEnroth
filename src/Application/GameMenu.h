#pragma once

#include <memory>

#include "GUI/CommandHandler.h"

namespace Io {
class Mouse;
} // namespace Io

class Menu : public CommandHandler {
 public:
    Menu();
    ~Menu();

    void MenuLoop();

 private:
    std::shared_ptr<Io::Mouse> mouse = nullptr;

    void EventLoop();
    virtual void handleEscape() override;
    virtual void handleQuickLoad() override;
};
