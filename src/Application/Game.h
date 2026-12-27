#pragma once

#include <memory>
#include <string_view>

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

using Io::Mouse;

class Engine;
struct DecalBuilder;
class PlatformApplication;
class Platform;
class Menu;

class Game {
 public:
    Game(PlatformApplication *application, std::shared_ptr<GameConfig> config);
    ~Game();

    int run();

 private:
    /**
     * Runs the game that was picked in the menus until the player leaves it.
     *
     * @return                          Name of the state to go on with, empty if exit was picked in the menus.
     */
    std::string_view loop();
    void processQueuedMessages();
    void gameLoop();
    void onPressSpace();

 private:
    PlatformApplication *_application = nullptr;
    std::shared_ptr<GameConfig> _config;
    std::unique_ptr<Menu> _menu;
    DecalBuilder *_decalBuilder = nullptr;
};

extern std::unique_ptr<GraphicsImage> gamma_preview_image; // 506E40
