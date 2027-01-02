#include "PlayingState.h"

#include <optional>
#include <string>

#include "Application/GameConfig.h"

#include "Engine/Data/AwardEnums.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/DecalBuilder.h"
#include "Engine/Graphics/Lighting.h"
#include "Engine/Graphics/LightsStack.h"
#include "Engine/Graphics/Overlays.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Graphics/TurnBasedOverlay.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Localization.h"
#include "Engine/MapEnums.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/PartyPlacement.h"
#include "Engine/Random/Random.h"
#include "Engine/SaveLoad.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/ProgramGui.h"
#include "GUI/Screens/OpenScreens.h"
#include "GUI/Widgets/CharacterPortraitWidget.h"
#include "GUI/Widgets/ItemGrid.h"
#include "GUI/Screens/DialogueScreen.h"
#include "GUI/Screens/GameScreen.h"
#include "GUI/Screens/MovieScreen.h"
#include "GUI/Widgets/StatusBar.h"
#include "GUI/Toolkit/Gui.h"

#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

/**
 * Loads the level of `Engine::_pendingTransition` with the full-screen loading picture, and starts the game's clock.
 *
 * @param isLoadingGame                 Whether the level comes from a save.
 */
static void startLevel(bool isLoadingGame) {
    pPartyActionQueue->uNumActions = 0;

    pTurnEngine->End(false);
    pParty->bTurnBasedModeOn = false; // Make sure turn engine and party turn based mode flag are in sync.

    DoPrepareWorld(isLoadingGame, 1);
    gameTimer->setPaused(false);
    engineFlags |= ENGINE_SKIP_NEXT_USER_INPUT;
}

/**
 * Plays a frame of the world and of the screens that it goes on under.
 */
static void updateWorld() {
    engine->particle_engine->UpdateParticles();
    engine->decal_builder->bloodsplat_container->uNumBloodsplats = 0;
    if (engine->uNumStationaryLights_in_pStationaryLightsStack != pStationaryLightsStack->uNumLightsActive)
        engine->uNumStationaryLights_in_pStationaryLightsStack = pStationaryLightsStack->uNumLightsActive;

    keyboardInputHandler->GenerateInputActions();
    if (engine->_pendingDialogueNpcId) {
        initializeNPCDialogue(*engine->_pendingDialogueNpcId, false);
        engine->_pendingDialogueNpcId.reset();
    }
    if (std::optional<EvtContinuation> event = engine->_pendingEvent) {
        engine->_pendingEvent.reset();
        runEvent(event->context, event->step);
    }
    CastSpellInfoHelpers::castSpell();

    pMediaPlayer->HouseMovieLoop();

    gameTimer->tick();
    animTimer->tick();

    if (animTimer->isPaused() && !gameTimer->isPaused())
        animTimer->setPaused(false);
    if (gameTimer->isTurnBased() && !pParty->bTurnBasedModeOn)
        gameTimer->setTurnBased(false);
    if (!gameTimer->isPaused() && uGameState == GAME_STATE_PLAYING) {
        onTimer();

        if (!gameTimer->isTurnBased()) {
            _494035_timed_effects__water_walking_damage__etc(gameTimer->dt());
        } else {
            // Need to process party death in turn-based mode.
            maybeWakeSoloSurvivor();
            updatePartyDeathState();
            if (engine->config->gameplay.TurnBasedFocusSkipsIncapacitated.value())
                dropFocusFromIncapacitatedCharacter();
        }

        if (engineFlags & ENGINE_SKIP_NEXT_WORLD_UPDATE) {
            engineFlags &= ~ENGINE_SKIP_NEXT_WORLD_UPDATE;
        } else {
            Actor::UpdateActorAI();
            UpdateUserInput_and_MapSpecificStuff();
        }
    }

    pAudioPlayer->UpdateSounds();

    gameScreen()->updateStatusBarHint();
    engine->_statusBar->update();
    turnBasedOverlay.update(animTimer->dt(), pTurnEngine->turn_stage);

    pParty->updateDelayedReaction();
    pParty->updateCharactersAndHirelingsEmotions();
    engine->SetSaturateFaces(pParty->checkPartyPerceptionAgainstCurrentMap());
    updateEnchantmentAnimation(gameTimer->dt());
    if (!pMovie_Track) // The screen's effects and the animations over the portraits wait for a house's movie to end.
        engine->spell_fx_renderer->passTime(gameTimer->dt());
    if (!gameTimer->isPaused())
        pWeather->update();
}

/**
 * Revives the dead party a week later, in Harmondale or before that on Emerald Island.
 */
static void respawnParty() {
    if (pMovie_Track)
        pMediaPlayer->Unload();
    ++pParty->uNumDeaths;
    for (Character &character : pParty->pCharacters)
        character.giveAward(AWARD_DEATHS);
    pParty->days_played_without_rest = 0;
    pParty->GetPlayingTime() += Duration::fromDays(7);
    pParty->last_regenerated = pParty->GetPlayingTime(); // No regeneration over the skipped week.
    pParty->uFlags &= ~(PARTY_FLAG_WATER_DAMAGE | PARTY_FLAG_BURNING);
    pParty->SetGold(0);
    pActiveOverlayList->Reset();
    pParty->pPartyBuffs.fill(SpellBuff());

    if (pParty->bTurnBasedModeOn) {
        pTurnEngine->End(true);
        pParty->bTurnBasedModeOn = false;
    }
    for (Character &character : pParty->pCharacters) {
        character.resetAllConditions();
        character.pCharacterBuffs.fill(
            SpellBuff()); // ???
                           // memset(pParty->pCharacters[i].conditions_times.data(),
                           // 0, 0xA0u); //(pConditions, 0, 160)
                           // memset(pParty->pCharacters[i].pCharacterBuffs.data(),
                           // 0, 0x180u); //(pCharacterBuffs[0], 0, 384)
        character.health = 1; // TODO(captainurist): MM8 respawns with full HP and SP, implement that for MM8.
    }
    pParty->setActiveCharacterIndex(0);

    MapId mapid;
    if (pParty->_questBits[QBIT_ESCAPED_EMERALD_ISLE]) {
        pParty->pos = Vec3f(-17331, 12547, 465); // respawn in harmondale
        pParty->_viewYaw = 0;
        mapid = MAP_HARMONDALE;
    } else {
        pParty->pos = Vec3f(12552, 1816, 193); // respawn on emerald isle
        pParty->_viewYaw = 512;
        mapid = MAP_EMERALD_ISLAND;
    }
    pParty->uFallStartZ = pParty->pos.z;
    pParty->_viewPitch = 0;
    pParty->velocity = Vec3f();
    // change map
    if (engine->_currentLoadedMapId != mapid) {
        engine->_pendingTransition = MapDestination(mapid, PartyPlacement(pParty->pos, pParty->_viewYaw, pParty->_viewPitch, 0));
        PrepareWorld(1);
    }
    animTimer->setPaused(false);
    gameTimer->setPaused(false);

    Actor::InitializeActors();

    int playerId = pParty->getRandomActiveCharacterId(vrng);

    if (playerId != -1)
        pParty->pCharacters[playerId].playReaction(SPEECH_CHEATED_DEATH);

    engine->_statusBar->setEvent(LSTR_ONCE_AGAIN_YOUVE_CHEATED_DEATH);
}

/**
 * Ends the party's life. Its hirelings leave, and it comes back after a movie.
 */
static void endPartyLife() {
    pAudioPlayer->stopSounds();
    pParty->pHirelings[0] = NPCData();
    pParty->pHirelings[1] = NPCData();
    for (int i = 0; i < (signed int)pNPCStats->uNumNewNPCs; ++i)
        if (pNPCStats->pNPCData[i].field_24)
            pNPCStats->pNPCData[i].flags &= ~NPC_HIRED;
    if (!playMovie("losegame", &respawnParty))
        respawnParty();
}

static void loadPendingGame() {
    std::string fileName = engine->_pendingLoadFileName;
    engine->_pendingLoadFileName.clear();
    loadGame(fileName);
}

FsmAction PlayingState::enter() {
    uGameState = GAME_STATE_PLAYING;
    gameScreen()->setShown(true);

    bool isLoadingGame = !engine->_pendingLoadFileName.empty();
    if (isLoadingGame)
        loadPendingGame();
    loadCharacterPortraits();
    engine->spell_fx_renderer->resetPlayerBuffAnims();
    startLevel(isLoadingGame);
    updateWorld(); // This frame already draws the level.
    return FsmAction::none();
}

FsmAction PlayingState::update() {
    if (uGameState == GAME_STATE_LOADING_GAME) {
        // The world that the party leaves doesn't run on.
    } else if (gui()->isLive(gameScreen()->page())) {
        updateWorld();
    } else { // The world, the portraits' emotions and the status bar's messages stand still under the Esc menu.
        engine->decal_builder->bloodsplat_container->uNumBloodsplats = 0; // The last frame put them on the ground, and every further one would do it again.
        gameScreen()->updateStatusBarHint();
        pParty->updateDelayedReaction();
    }

    if (pMovieWindow)
        return FsmAction::none();

    switch (uGameState) {
    default: assert(false); [[fallthrough]];
    case GAME_STATE_PLAYING:
        return FsmAction::none();
    case GAME_STATE_NEWGAME_OUT_GAMEMENU:
        return FsmAction::transition("newGame");
    case GAME_STATE_GAME_QUITTING_TO_MAIN_MENU:
        return FsmAction::transition("quit");
    case GAME_STATE_CHANGE_LOCATION:
        pAudioPlayer->stopSounds();
        PrepareWorld(0);
        break;
    case GAME_STATE_LOADING_GAME:
        gameTimer->setPaused(true);
        engine->ResetCursor_Palettes_LODs_Level_Audio_SFT_Windows(); // Closes the open screens while the party that they show is still there.
        loadPendingGame();
        loadCharacterPortraits();
        engine->spell_fx_renderer->resetPlayerBuffAnims();
        startLevel(true);
        break;
    case GAME_STATE_PARTY_DIED:
        endPartyLife();
        break;
    }
    uGameState = GAME_STATE_PLAYING;
    if (!pMovieWindow)
        updateWorld(); // This frame already draws the level that the party is in now.
    return FsmAction::none();
}

void PlayingState::exit() {
    engine->_pendingLoadFileName.clear(); // The player can ask for a load and a new game in the same frame. `enter()` would load the save then.
    gameTimer->setPaused(true);
    animTimer->setPaused(false); // The menus animate by it.
    engine->ResetCursor_Palettes_LODs_Level_Audio_SFT_Windows();
    gameScreen()->setShown(false);
    pParty->pPickedItem.Reset(); // The cursor would show it in the menus.
}
