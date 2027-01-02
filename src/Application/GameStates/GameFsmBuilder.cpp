#include "GameFsmBuilder.h"

#include <Engine/Engine.h>
#include <Library/Fsm/FsmBuilder.h>

#include <utility>
#include <memory>

#include "CreditsState.h"
#include "LoadSlotState.h"
#include "LoadStep2State.h"
#include "MainMenuState.h"
#include "PartyCreationState.h"
#include "PlayingState.h"
#include "StartState.h"
#include "VideoState.h"

std::unique_ptr<Fsm> GameFsmBuilder::buildFsm(std::string_view startingState) {
    FsmBuilder fsmBuilder;
    _buildIntroVideoSequence(fsmBuilder);
    _buildMainMenu(fsmBuilder);
    _buildGame(fsmBuilder);
    auto fsm = fsmBuilder.build(startingState);
    return fsm;
}

void GameFsmBuilder::_buildIntroVideoSequence(FsmBuilder &builder) {
    builder
    .state<StartState>("Start")
        .on("proceed").jumpTo("3DOVideo")

    .state<VideoState>("3DOVideo", VideoState::VIDEO_LOGO, "3dologo")
        .on("videoEnd").jumpTo("NWCVideo")

    .state<VideoState>("NWCVideo", VideoState::VIDEO_LOGO, "new world logo")
        .on("videoEnd").jumpTo("JVCVideo")

    .state<VideoState>("JVCVideo", VideoState::VIDEO_LOGO, "jvc")
        .on("videoEnd").jumpTo("IntroVideo")

    .state<VideoState>("IntroVideo", VideoState::VIDEO_INTRO, "Intro")
        .on("videoEnd").jumpTo("LoadStep2")

    .state<LoadStep2State>("LoadStep2")
        .on("done").jumpTo("MainMenu");
}

void GameFsmBuilder::_buildMainMenu(FsmBuilder &builder) {
    builder
    .state<MainMenuState>("MainMenu")
        .on("newGame").jumpTo("PartyCreation")
        .on("loadGame").jumpTo("LoadSlot")
        .on("quickLoadGame").jumpTo("Playing")
        .on("credits").jumpTo("Credits")
        .on("exitGame").exitFsm()

    .state<LoadSlotState>("LoadSlot")
        .on("slotConfirmed").jumpTo("Playing")
        .on("back").jumpTo("MainMenu")

    .state<CreditsState>("Credits")
        .on("back").jumpTo("MainMenu");
}

void GameFsmBuilder::_buildGame(FsmBuilder &builder) {
    builder
    .state<PartyCreationState>("PartyCreation")
        .on("accepted").jumpTo("OpeningVideo")
        .on("cancelled").jumpTo("MainMenu")

    .state<VideoState>("OpeningVideo", VideoState::VIDEO_STORY, "Intro Post")
        .on("videoEnd").jumpTo("Playing")

    .state<PlayingState>("Playing")
        .on("newGame").jumpTo("PartyCreation")
        .on("quit").jumpTo("MainMenu");
}
