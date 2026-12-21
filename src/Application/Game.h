#pragma once

#include <memory>
#include <string_view>

#include "GUI/CommandHandler.h"

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

using Io::Mouse;

class Engine;
struct DecalBuilder;
class PlatformApplication;
class Platform;
class Menu;

class Game : public CommandHandler {
 public:
    Game(PlatformApplication *application, std::shared_ptr<GameConfig> config);
    ~Game();

    int run();

 private:
    bool loop();
    void processQueuedMessages();
    virtual void handleEscape() override;
    virtual void handleQuickSave() override;
    virtual void handleQuickLoad() override;
    void gameLoop();
    void onPressSpace();

 private:
    PlatformApplication *_application = nullptr;
    std::shared_ptr<GameConfig> _config;
    std::unique_ptr<Menu> _menu;
    DecalBuilder *_decalBuilder = nullptr;
};

extern std::shared_ptr<GraphicsImage> gamma_preview_image;  // 506E40
