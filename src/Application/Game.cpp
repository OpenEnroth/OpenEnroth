#include "Game.h"

#include <cassert>
#include <memory>

#include "Application/GameStates/GameFsmBuilder.h"

#include "Engine/EngineGlobals.h"
#include "Engine/EngineIocContainer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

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
        _application->processMessages();
        if (engineFlags & ENGINE_APP_INACTIVE) {
            _application->waitForMessages();
            continue;
        }

        gui()->runTimers();
        fsm->update();
        presentFrame();
    }
    fsm->stop();

    // Clean up primary window should be the only one left now
    pPrimaryWindow = nullptr;
    assert(lWindowList.empty());

    return 0;
}
