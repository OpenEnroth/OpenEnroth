#include "Game.h"

#include <cassert>
#include <memory>

#include "Application/GameStates/GameFsmBuilder.h"

#include "Engine/EngineGlobals.h"
#include "Engine/EngineIocContainer.h"

#include "GUI/Screens/OpenScreens.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/UiPresentation.h"

#include "Io/Mouse.h"

#include "Library/Fsm/Fsm.h"
#include "Library/Platform/Application/PlatformApplication.h"

#include "GameWindowHandler.h"

Game::Game(PlatformApplication *application, std::shared_ptr<GameConfig> config) {
    _application = application;
    _config = config;
    _decalBuilder = EngineIocContainer::ResolveDecalBuilder();
}

Game::~Game() = default;

int Game::run() {
    window->activate();

    const auto *windowHandler = _application->component<GameWindowHandler>();
    std::unique_ptr<Fsm> fsm = GameFsmBuilder::buildFsm("Start");
    while (!fsm->hasReachedExitState() && !windowHandler->isClosing()) {
        if (engineFlags & ENGINE_APP_INACTIVE)
            _application->waitForMessages();
        _application->processMessages();
        if (engineFlags & ENGINE_APP_INACTIVE)
            continue;

        gui()->runTimers();
        fsm->update();
        mouse->updateMouseLook();
        presentFrame();
    }
    fsm->stop();

    pPrimaryWindow = nullptr;
    assert(gui()->root()->children().empty() && "Leaking screens");

    return 0;
}
