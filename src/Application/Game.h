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

class Game {
 public:
    Game(PlatformApplication *application, std::shared_ptr<GameConfig> config);
    ~Game();

    /**
     * Runs the program: the main menu, the movies and the game are states of a state machine, see `GameFsmBuilder`, and
     * this is the one loop that gives them the input and the frames. A frame has three parts: the events, then the
     * timers and the update of the state, then the layout and the painting. Returns when the player exits or closes the
     * window.
     *
     * @return                          Exit code.
     */
    int run();

 private:
    PlatformApplication *_application = nullptr;
    std::shared_ptr<GameConfig> _config;
    DecalBuilder *_decalBuilder = nullptr;
};
