#pragma once

#include <array>
#include <unordered_map>
#include <string>
#include <string_view>

#include "Engine/Graphics/Overlays.h"
#include "Engine/Party.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/Timer.h"

#include "Core/Time/Time.h"

#include "Utility/Memory/Blob.h"

// Autosave file name. Note that it's not localized, unlike the autosave title displayed in-game.
constexpr std::string_view autosaveFileName = "autosave.mm7";

// Quicksave file name prefix. Full quicksave file names also contain a number, e.g. "quicksave1.mm7".
constexpr std::string_view quickSaveFileNamePrefix = "quicksave";

struct SaveGameHeader {
    std::string name; // Save name, as displayed in the save list in-game.
    std::string locationName; // Name of the map, e.g. "out01.odm".
    Time playingTime; // Game time of the save.
};

struct SaveGame {
    SaveGameHeader header;
    Party party;
    Timer eventTimer;
    ActiveOverlayList overlays;
    std::array<NPCData, 501> npcData;
    std::array<uint16_t, 51> npcGroups;
    std::unordered_map<std::string, Blob> mapDeltas;
    Blob thumbnail;
};

struct SaveGameLite {
    SaveGameHeader header;
    Blob thumbnail;
};

/** Runtime storage for map deltas from the currently loaded save. */
extern std::unordered_map<std::string, Blob> pMapDeltas;

/**
 * @param fileName                      Name of a save file that can be loaded, see `canLoadGame()`.
 */
void loadGame(std::string_view fileName);

/**
 * Has the game go to a save once the frame's input is handled and the open screens are closed.
 *
 * @param fileName                      Name of a save file that can be loaded, see `canLoadGame()`.
 */
void requestLoad(std::string_view fileName);
Blob createSaveData(bool resetWorld, std::string_view title);

/**
 * Saves the game over the last autosave, unless the party is in the Arena. When that fails, the player can miss the
 * message, because the map change or the new game that follows stops the sounds and covers the status bar.
 */
void autoSave();

/**
 * Saves the game and says so in the status bar.
 *
 * @param fileName                      Name of the file to save into, e.g. "save000.mm7". Pass an empty string to save
 *                                      into the first free `saveNNN.mm7`.
 * @param title                         Save title to display in the save list in-game.
 * @return                              Whether the file was written.
 */
bool doSavegame(std::string fileName, std::string_view title);
void saveNewGame();

void quickSaveGame();

/**
 * Has the game go to the quick save, see `requestLoad()`, and plays a sound for that. When it can't be loaded, plays
 * the error sound and says so in the status bar.
 *
 * @return                              Whether it can be loaded.
 */
bool quickLoadGame();

/**
 * Reads the whole save to check it.
 *
 * @param fileName                      Name of the file to check, e.g. "save000.mm7".
 * @return                              Whether the save can be loaded. It can't if it's missing, is damaged, or needs a
 *                                      map that doesn't exist.
 */
bool canLoadGame(std::string_view fileName);

std::string getCurrentQuickSave();
