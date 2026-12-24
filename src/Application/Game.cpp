#include "Game.h"

#include <algorithm>
#include <cassert>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <memory>

#include "Arcomage/Arcomage.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Data/HouseEnumFunctions.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/DecalBuilder.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Graphics/LightsStack.h"
#include "Engine/Graphics/Lighting.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Overlays.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/TurnBasedOverlay.h"
#include "Engine/Commands.h"
#include "Engine/Localization.h"
#include "Engine/PartyPlacement.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Random/Random.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Tables/MapTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/UiPresentation.h"
#include "GUI/UI/UIBooks.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIBranchlessDialogue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UITransition.h"
#include "GUI/UI/UIMainMenu.h"
#include "GUI/UI/UIGameOver.h"
#include "GUI/UI/UIPartyCreation.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UISpell.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/ItemGrid.h"

#include "Io/Mouse.h"
#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Fsm/Fsm.h"
#include "Library/Signals/DeferredCalls.h"

#include "Utility/String/Format.h"
#include "Utility/ScopeGuard.h"

#include "Application/GameStates/GameFsmBuilder.h"

#include "GameWindowHandler.h"

Game::Game(PlatformApplication *application, std::shared_ptr<GameConfig> config) {
    _application = application;
    _config = config;
    _decalBuilder = EngineIocContainer::ResolveDecalBuilder();
}

Game::~Game() = default;

int Game::run() {
    window->activate();
    ::eventLoop->processMessages(eventHandler);

    std::string_view startingState = "Start";
    // Need to have this do/while external loop till we remove entirely all the states
    do {
        {
            Fsm *fsm = application->installComponent(GameFsmBuilder::buildFsm(startingState));
            MM_AT_SCOPE_EXIT(application->removeComponent<Fsm>());
            while (!fsm->hasReachedExitState()) {
                fsm->update();

                presentFrame(drawBlackBackground, [] { engine->drawOverlay(); });
                MessageLoopWithWait();
            }
        }

        // Here we're still running the rest of the loops as usual.
        uGameState = GAME_STATE_PLAYING;
        if (!loop()) {
            break;
        } else {
            startingState = "MainMenu";
        }
    } while (true);

    // Clean up primary window should be the only one left now
    assert(lWindowList.size() == 1);
    pPrimaryWindow = nullptr;

    return 0;
}

bool Game::loop() {
    while (true) {
        if (GetCurrentMenuID() == MENU_EXIT_GAME) {
            return false;
        } else if (GetCurrentMenuID() == MENU_LoadingProcInMainMenu) {
            uGameState = GAME_STATE_PLAYING;
            gameLoop();
            if (uGameState == GAME_STATE_NEWGAME_OUT_GAMEMENU) {
                SetCurrentMenuID(MENU_NEWGAME);
                uGameState = GAME_STATE_PLAYING;
                continue;
            }
            break;
        } else if (GetCurrentMenuID() == MENU_NEWGAME) {
            pActiveOverlayList->Reset();
            if (!PartyCreationUI_Loop())
                break;

            pParty->pPickedItem.itemId = ITEM_NULL;

            engine->_pendingTransition = MapDestination(MAP_EMERALD_ISLAND, MAP_START_POINT_PARTY);

            bFlashQuestBook = true;
            pMediaPlayer->PlayFullscreenMovie("Intro Post");
            saveNewGame();
            if (engine->config->debug.NoMargaret.value())
                pParty->_questBits.set(QBIT_EMERALD_ISLAND_MARGARET_TOUR_OFF);

            gameLoop();
            if (uGameState == GAME_STATE_NEWGAME_OUT_GAMEMENU) {
                SetCurrentMenuID(MENU_NEWGAME);
                uGameState = GAME_STATE_PLAYING;
                continue;
            } else if (uGameState == GAME_STATE_GAME_QUITTING_TO_MAIN_MENU) {
                break;
            }
            assert(false && "Invalid game state");
        } else if (GetCurrentMenuID() == MENU_5 || GetCurrentMenuID() == MENU_LoadingProcInMainMenu) {
            uGameState = GAME_STATE_PLAYING;
            gameLoop();
        }
        if (uGameState == GAME_STATE_LOADING_GAME) {
            SetCurrentMenuID(MENU_5);
            uGameState = GAME_STATE_PLAYING;
            continue;
        }
        if (uGameState == GAME_STATE_NEWGAME_OUT_GAMEMENU) {
            SetCurrentMenuID(MENU_NEWGAME);
            uGameState = GAME_STATE_PLAYING;
            continue;
        }
        if (uGameState == GAME_STATE_GAME_QUITTING_TO_MAIN_MENU) {  // from the loaded game
            uGameState = GAME_STATE_PLAYING;
            break;
        }
    }

    return true;
}

void Game::runInput() {
    if (engine->_pendingDialogueNpcId) {
        initializeNPCDialogue(*engine->_pendingDialogueNpcId, false);
        engine->_pendingDialogueNpcId.reset();
    }

    processGuiEvents();

    if (!isModalWindowActive()) // A spell cast before the Esc menu opened waits until it closes.
        CastSpellInfoHelpers::castSpell();
}

/**
 * Draws a frame of the game, and advances what the interface animates.
 */
static void drawFrame() {
    passEnchantmentAnimationTime(gameTimer->dt());
    engine->Draw(); // A potion enchants an item in here, whose time starts in the next frame.
    endEnchantmentAnimation();
    pParty->updateCharactersAndHirelingsEmotions();
}

/**
 * Draws a frame of the Esc menu, the only modal window of a game. The world, the portraits' emotions and the status
 * bar's messages stand still under it.
 */
static void drawModalFrame() {
    GameUI_WritePointedObjectStatusString();
    pParty->updateDelayedReaction();
    presentFrame([] {
        if (gameScreen()->showsWorldAroundView())
            engine->drawWorld();
    }, [] { mouse->DrawCursor(); });
}

void Game::gameLoop() {
    pPrimaryWindow->layer()->setVisible(true);
    MM_AT_SCOPE_EXIT(pPrimaryWindow->layer()->setVisible(false));

    bool bLoading;
    MapId mapid;

    bLoading = sCurrentMenuID == MENU_LoadingProcInMainMenu;
    SetCurrentMenuID(MENU_NONE);
    if (bLoading) {
        uGameState = GAME_STATE_PLAYING;
        assert(!engine->_pendingLoadFileName.empty());
        loadGame(std::exchange(engine->_pendingLoadFileName, {}));
    }

    extern bool use_music_folder;
    GameUI_LoadPlayerPortraitsAndVoices();
    engine->spell_fx_renedrer->resetPlayerBuffAnims();
    // pAudioPlayer->SetMusicVolume(engine->config->music_level);

    while (true) {
        deferredCalls().clearInput();

        pPartyActionQueue->uNumActions = 0;

        pTurnEngine->End(false);
        pParty->bTurnBasedModeOn = false;  // Make sure turn engine and party turn based mode flag are in sync.

        DoPrepareWorld(bLoading, 1);
        gameTimer->setPaused(false);
        engineFlags |= ENGINE_SKIP_NEXT_USER_INPUT;
        // uGame_if_0_else_ui_id__11_save__else_load__8_drawSpellInfoPopup__22_final_window__26_keymapOptions__2_options__28_videoOptions
        // = 0;
        current_screen_type = SCREEN_GAME;

        bool game_finished = false;
        do {
            MessageLoopWithWait();

            if (!pArcomageGame->isInProgress() && !isModalWindowActive()) { // The world and its keys wait under both.
                engine->particle_engine->UpdateParticles();
                engine->decal_builder->bloodsplat_container->uNumBloodsplats = 0;
                if (engine->uNumStationaryLights_in_pStationaryLightsStack != pStationaryLightsStack->uNumLightsActive)
                    engine->uNumStationaryLights_in_pStationaryLightsStack = pStationaryLightsStack->uNumLightsActive;

                keyboardInputHandler->GenerateInputActions();
            }
            runInput();
            if (pArcomageGame->isInProgress()) {
                ArcomageGame::runFrame();
                continue;
            }
            if (isModalWindowActive()) {
                drawModalFrame();
                continue;
            }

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

            GameUI_WritePointedObjectStatusString();
            engine->_statusBar->update();
            turnBasedOverlay.update(animTimer->dt(), pTurnEngine->turn_stage);

            if (uGameState == GAME_STATE_PLAYING) {
                pParty->updateDelayedReaction();
                drawFrame();
                continue;
            }

            if (uGameState == GAME_STATE_CHANGE_LOCATION) {
                pAudioPlayer->stopSounds();
                PrepareWorld(0);
                uGameState = GAME_STATE_PLAYING;
                continue;
            }

            // if ((signed int)uGameState <= GAME_STATE_5 || uGameState ==
            // GAME_STATE_GAME_QUITTING_TO_MAIN_MENU)//GAME_STATE_NEWGAME_OUT_GAMEMENU,
            // GAME_STATE_LOADING_GAME
            if (uGameState == GAME_STATE_LOADING_GAME ||
                uGameState == GAME_STATE_NEWGAME_OUT_GAMEMENU ||
                uGameState == GAME_STATE_5 ||
                uGameState == GAME_STATE_GAME_QUITTING_TO_MAIN_MENU) {
                game_finished = true;
                continue;
            }
            if (uGameState == GAME_STATE_FINAL_WINDOW) {
                presentFrame(drawBlackBackground);
                continue;
            }
            if (uGameState != GAME_STATE_PARTY_DIED) {
                drawFrame();  // when could this occur - can it be dropped?
                continue;
            }
            if (uGameState == GAME_STATE_PARTY_DIED) {
                pAudioPlayer->stopSounds();
                pParty->pHirelings[0] = NPCData();
                pParty->pHirelings[1] = NPCData();
                for (int i = 0; i < (signed int)pNPCStats->uNumNewNPCs; ++i)
                    if (pNPCStats->pNPCData[i].field_24)
                        pNPCStats->pNPCData[i].flags &= ~NPC_HIRED;
                pMediaPlayer->PlayFullscreenMovie("losegame");
                if (pMovie_Track)
                    pMediaPlayer->Unload();
                ++pParty->uNumDeaths;
                for (Character &character : pParty->pCharacters)
                    character.giveAward(AWARD_DEATHS);
                pParty->days_played_without_rest = 0;
                pParty->GetPlayingTime() += Duration::fromDays(7);  // += 2580480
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
                        SpellBuff());  // ???
                                       // memset(pParty->pCharacters[i].conditions_times.data(),
                                       // 0, 0xA0u);//(pConditions, 0, 160)
                                       // memset(pParty->pCharacters[i].pCharacterBuffs.data(),
                                       // 0, 0x180u);//(pCharacterBuffs[0], 0, 384)
                    character.health = 1; // TODO(captainurist): MM8 respawns with full HP and SP, implement that for MM8.
                }
                pParty->setActiveCharacterIndex(0);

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
                uGameState = GAME_STATE_PLAYING;

                // TODO(captainurist): input queued for the next frame runs after the respawn, unless the map changed or
                //                     the losegame movie played. Should it be dropped here?
            }
        } while (!game_finished);

        gameTimer->setPaused(true);
        engine->ResetCursor_Palettes_LODs_Level_Audio_SFT_Windows();
        if (uGameState == GAME_STATE_LOADING_GAME) {
            GameUI_LoadPlayerPortraitsAndVoices();
            uGameState = GAME_STATE_PLAYING;
            bLoading = true;
            continue;
        }
        break;
    }
    current_screen_type = SCREEN_VIDEO;
}
