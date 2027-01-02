#pragma once

#include <memory>
#include <string_view>

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

using Io::Mouse;

class Engine;
class PlatformApplication;
class Platform;

class Game {
 public:
    explicit Game(PlatformApplication *application);
    ~Game();

    /**
     * Runs the program. The main menu, the movies and the game are states of a state machine, see `GameFsmBuilder`, and
     * this is the one loop that gives them the input and the frames. A frame handles the events first, then the timers
     * and the update of the state, then the layout and the painting. Returns when the player exits or closes the
     * window.
     *
     * @return                          Exit code.
     */
    int run();

 private:
    PlatformApplication *_application = nullptr;
};
