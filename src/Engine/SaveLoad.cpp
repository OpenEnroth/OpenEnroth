#include "SaveLoad.h"

#include <cassert>
#include <unordered_map>
#include <string>
#include <string_view>
#include <memory>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/PartyPlacement.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Resources/LOD.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "Engine/Objects/SpriteObject.h"

#include "Engine/Snapshots/CompositeSnapshots.h"

#include "Engine/Spells/CastSpellInfo.h"

#include "GUI/GUIMessageQueue.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIStatusBar.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Snapshots/SnapshotSerialization.h"
#include "Library/Image/Pcx.h"
#include "Library/Logger/Logger.h"
#include "Library/LodFormats/LodFormats.h"

#include "Utility/Exception.h"

std::unordered_map<std::string, Blob> pMapDeltas;

bool loadGame(std::string_view fileName) {
    SaveGame state;
    try {
        // Blob::copy below detaches from the underlying file so subsequent saves to the same path are not blocked.
        deserialize(Blob::copy(ufs->read(fmt::format("saves/{}", fileName))), &state, tags::via<SaveGame_MM7>);
        if (!pGames_LOD->exists(state.header.locationName))
            throw Exception("Map '{}' doesn't exist", state.header.locationName);
    } catch (const std::exception &e) {
        pAudioPlayer->playUISound(SOUND_error);
        MM_ERROR("Couldn't load savegame '{}': {}", fileName, e.what());
        return false;
    }
    engine->_lastLoadedSaveFileName = fileName;

    // What's left was meant for the old game.
    engine->_messageQueue->clearAll();
    CastSpellInfoHelpers::clearSpellQueue();

    // TODO(captainurist): remained from Party::Reset, doesn't really belong here (or in Party::Reset).
    current_character_screen_window = WINDOW_CHARACTER_STATS;
    if (pParty->bTurnBasedModeOn) {
        pTurnEngine->End(false);
        pParty->bTurnBasedModeOn = false;
    }
    mouse->pickedItemOffset = {}; // A save doesn't say where the held item is grabbed.

    // Move loaded state to global variables.
    *pParty = std::move(state.party);
    *gameTimer = std::move(state.eventTimer);
    *pActiveOverlayList = std::move(state.overlays);
    pNPCStats->pNPCData = std::move(state.npcData);
    pNPCStats->pGroups = std::move(state.npcGroups);
    pMapDeltas = std::move(state.mapDeltas);

    // Patch up the game timer.
    gameTimer->setPaused(true); // We're loading the game now => game timer is paused.
    gameTimer->setTurnBased(false);

    // We always start in realtime after loading a game.
    pParty->bTurnBasedModeOn = false;

    // Vanilla MM7's evil temples and Reanimate could make a Lich a zombie. Only the temples swapped in a zombie face,
    // 23 or 24, and they kept the Lich face in uPrevFace.
    for (Character &character : pParty->pCharacters) {
        if (character.classType == CLASS_LICH && character.IsZombie()) {
            character.conditions.reset(CONDITION_ZOMBIE);
            if (character.uCurrentFace == 23 || character.uCurrentFace == 24) {
                character.uCurrentFace = character.uPrevFace;
                character.uVoiceID = character.uPrevVoiceID;
            }
        }
    }

    pParty->setActiveCharacterIndex(-1);
    pParty->setActiveToFirstCanAct();

/*
    for (int i = 0; i < 4; ++i) {
        if (pParty->pCharacters[i].uQuickSpell) {
            AA1058_PartyQuickSpellSound[i].AddPartySpellSound(
                pParty->pCharacters[i].uQuickSpell, i + 1);
        }

        for (int j = 0; j < 2; ++j) {
            int uEquipIdx = pParty->pCharacters[i].pEquipment[j];
            if (uEquipIdx) {
                int pItemID = pParty->pCharacters[i]
                                  .pInventoryItemList[uEquipIdx - 1]
                                  .uItemID;
                if (pItemTable->pItems[pItemID].uEquipType == ITEM_TYPE_WAND &&
                    pItemID) {
                    assert(false); // looks like offset in player's inventory
                                   // and wand_lut much like case in 0042ECB5
                    stru_A750F8[i].AddPartySpellSound(
                        wand_spell_ids[pItemID], i + 9);
                }
            }
        }
    }
*/
    current_screen_type = SCREEN_GAME;
    speakingNpcId = 0;
    npcIdToDismissAfterDialogue = 0;

    SetUserInterface(pParty->alignment);

    // TODO(captainurist): the start point is a placeholder, the save carries the party's position and the loaders
    //                     skip placement when loading. MapDestination has no way to say that.
    engine->_pendingTransition = MapDestination(pMapTable->GetMapInfo(state.header.locationName), MAP_START_POINT_PARTY);

    engineFlags |= ENGINE_LOADING_SAVEGAME | ENGINE_SKIP_NEXT_WORLD_UPDATE;

    // pAudioPlayer->SetMusicVolume(engine->config->music_level);
    // pAudioPlayer->SetMasterVolume(engine->config->sound_level);

    // TODO: disable flashing for all books until we save state to savegame file
    bFlashQuestBook = false;
    bFlashAutonotesBook = false;
    bFlashHistoryBook = false;
    return true;
}

Blob createSaveData(bool resetWorld, std::string_view title) {
    std::string currentMapName = pMapTable->pInfos[engine->_currentLoadedMapId].fileName;

    // Populate SaveGameState from global variables.
    SaveGame state;
    state.header.name = title;
    state.header.locationName = currentMapName;
    state.header.playingTime = pParty->GetPlayingTime();
    state.party = *pParty;
    state.eventTimer = *gameTimer;
    state.overlays = *pActiveOverlayList;
    state.npcData = pNPCStats->pNPCData;
    state.npcGroups = pNPCStats->pGroups;

    // Populate map deltas.
    if (resetWorld) {
        // New game - copy ddm & dlv files from games.lod.
        for (const std::string &name : pGames_LOD->ls())
            if (name.ends_with(".ddm") || name.ends_with(".dlv"))
                state.mapDeltas[name] = pGames_LOD->read(name);
    } else {
        // Location change - copy from current save & serialize current location delta.
        // Blob is move-only, so we need explicit copies.
        for (const auto &[key, value] : pMapDeltas)
            state.mapDeltas[key] = Blob::share(value);

        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            pIndoor->lastVisitTime = pParty->GetPlayingTime();
        } else {
            pOutdoor->lastVisitTime = pParty->GetPlayingTime();
        }
        CompactLayingItemsList();

        Blob uncompressed;
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            serialize(*pIndoor, &uncompressed, tags::via<IndoorDelta_MM7>);
        } else {
            assert(uCurrentlyLoadedLevelType == LEVEL_OUTDOOR);
            serialize(*pOutdoor, &uncompressed, tags::via<OutdoorDelta_MM7>);
        }

        std::string deltaName = currentMapName;
        size_t pos = deltaName.find_last_of('.');
        deltaName[pos + 1] = 'd';
        state.mapDeltas[deltaName] = lod::encodeCompressedDataMm7(uncompressed);
    }

    // Capture thumbnail.
    state.thumbnail = pcx::encode(render->MakeViewportScreenshot(150, 112));

    Blob blob;
    serialize(state, &blob, tags::via<SaveGame_MM7>);

    // Update pMapDeltas global with new state.
    pMapDeltas = std::move(state.mapDeltas);

    return blob;
}

/**
 * Writes a save. The file that's written over stays as it was if there's no space on the disk for the new one.
 *
 * @param path                          Path of the file to write, e.g. "saves/save000.mm7".
 * @param save                          Contents of the file.
 * @throws std::runtime_error           If the save can't be written.
 */
static void writeSave(std::string_view path, const Blob &save) {
    std::string tempPath = fmt::format("{}.tmp", path);
    try {
        ufs->write(tempPath, save); // Opening a file for writing empties it, so check first that the new save fits.
    } catch (const std::exception &) {
        ufs->remove(tempPath);
        throw;
    }
    ufs->remove(tempPath);
    ufs->write(path, save);
}

/**
 * Saves the game. If the file can't be written, plays the error sound and says so in the status bar.
 *
 * @param resetWorld                    Whether to save all maps in their initial state, for a new game.
 * @param path                          Path of the file to save into, e.g. "saves/save000.mm7".
 * @param title                         Save title to display in the save list in-game.
 * @return                              Whether the file was written.
 */
static bool saveGame(bool resetWorld, std::string_view path, std::string_view title) {
    assert(!title.empty());
    assert(engine->_currentLoadedMapId != MAP_ARENA);

    Blob blob = createSaveData(resetWorld, title);

    try {
        writeSave(path, blob);
    } catch (const std::exception &e) {
        pAudioPlayer->playUISound(SOUND_error);
        engine->_statusBar->setEvent(LSTR_COULDNT_SAVE_THE_GAME);
        MM_ERROR("Couldn't save the game: {}", e.what());
        return false;
    }

    return true;
}

void autoSave() {
    if (engine->_currentLoadedMapId == MAP_ARENA)
        return; // There's no saving in the Arena.

    saveGame(false, fmt::format("saves/{}", autosaveFileName), localization->str(LSTR_AUTOSAVE));
}

void doSavegame(std::string fileName, std::string_view title) {
    assert(engine->_currentLoadedMapId != MAP_ARENA); // Not Arena.

    if (fileName.empty()) {
        for (int i = 0;; i++) { // New save, pick the first free numbered name.
            fileName = fmt::format("save{:03}.mm7", i);
            if (!ufs->exists(fmt::format("saves/{}", fileName)))
                break;
        }
    }

    if (!saveGame(false, fmt::format("saves/{}", fileName), title))
        return; // The player can pick another slot.

    GUI_UpdateWindows();
    pGUIWindow_CurrentMenu = nullptr;
    current_screen_type = SCREEN_GAME;

    gameTimer->setPaused(false);
    engine->_statusBar->setEvent(LSTR_GAME_SAVED);
}

void saveNewGame() {
    engine->_currentLoadedMapId = MAP_EMERALD_ISLAND;
    engine->_lastLoadedSaveFileName.clear(); // Otherwise the save menu would pre-select a save from a previous playthrough.
    pParty->pos.x = 12552;
    pParty->pos.y = 800;
    pParty->pos.z = 193;

    pParty->uFallStartZ = 193;

    pParty->_viewPitch = 0;
    pParty->_viewYaw = 512;

    saveGame(true, fmt::format("saves/{}", autosaveFileName), localization->str(LSTR_AUTOSAVE));
}

void quickSaveGame() {
    assert(engine->_currentLoadedMapId != MAP_ARENA); // Not Arena.

    int lastQuickSave = engine->config->gameplay.QuickSavesCount.value();
    engine->config->gameplay.QuickSavesCount.cycleIncrement();
    if (!saveGame(false, fmt::format("saves/{}", getCurrentQuickSave()), localization->str(LSTR_QUICKSAVE))) {
        engine->config->gameplay.QuickSavesCount.setValue(lastQuickSave); // A quick load still loads the last quicksave.
        return;
    }
    engine->_statusBar->setEvent(LSTR_GAME_SAVED);
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
}

void quickLoadGame() {
    if (loadGame(getCurrentQuickSave())) {
        uGameState = GAME_STATE_LOADING_GAME;
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    }
}

std::string getCurrentQuickSave() {
    return fmt::format("{}{}.mm7", quickSaveFileNamePrefix, engine->config->gameplay.QuickSavesCount.value());
}
