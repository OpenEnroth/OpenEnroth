#pragma once

#include <cstdint>
#include <initializer_list>
#include <utility>
#include <string>
#include <type_traits>

#include "Engine/Data/HouseEnums.h"
#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/SpriteEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/MapEnums.h"
#include "Engine/PartyEnums.h"
#include "Engine/Data/SoundEnums.h"
#include "Engine/Graphics/FaceEnums.h"
#include "GUI/GUIEnums.h"
#include "GUI/GUIDialogues.h"

#include "Core/Time/Time.h"

#include "Library/Config/ConfigEntry.h"
#include "Library/Geometry/Rect.h"

#include "TestController.h"

class CommonTapeRecorder {
 public:
    explicit CommonTapeRecorder(TestController *controller);

    /**
     * Creates a tape object that will record changes in a value computed by the provided callback throughout the
     * execution of a trace.
     *
     * The callback is called on every frame, and also before and after running the trace, and unique values are stored
     * on a tape. This effectively means that if, for example, the provided callback always returns the same value,
     * then you'll get a tape of size 1.
     *
     * A typical use case is to create a tape, call `TestController::playTraceFromTestData` to play a trace, then check
     * the data stored on the tape.
     *
     * @param callback                  Callback that will calculate the values to store on a tape.
     * @return                          Tape object.
     */
    template<class Callback, class T = std::decay_t<std::invoke_result_t<Callback>>>
    TestTape<T> custom(Callback callback) {
        return _controller->recordTape(std::move(callback));
    }

    TestTape<int64_t> totalExperience();

    TestTape<int> totalHp();

    TestTape<int> totalItemCount();

    TestTape<int> totalItemCount(ItemId itemId);

    TestTape<int> totalItemCount(ItemType itemType);

    TestTape<int> totalHirelings();

    TestTape<bool> hasItem(ItemId itemId);

    TestTape<int> gold();

    TestTape<int> food();

    TestTape<int> reputation();

    TestTape<int> deaths();

    TestTape<MapId> map();

    TestTape<ScreenType> screen();

    TestTape<WindowType> characterScreenPage(); // `WINDOW_NULL` while the character screen is closed.

    TestTape<std::string> statusBar();

    TestTape<DialogueId> dialogueType();

    TestTape<Time> time();

    TestTape<bool> turnBasedMode();

    template<class T>
    TestTape<T> config(const ConfigEntry<T> &entry) {
        return custom([&] { return entry.value(); });
    }

    TestTape<int> mapItemCount();

    TestTape<int> mapItemCount(ItemId itemId);

    TestTape<HouseId> house();

    TestMultiTape<SpriteId> sprites();

    TestTape<int> activeCharacterIndex(); // Remember that -1 means none!

    TestTape<bool> questBit(QuestBit bit);

    TestTape<DoorState> doorState(int doorId); // The door must exist on every taped frame, and loading screens have no doors.

    TestMultiTape<DoorState> doorStates(std::initializer_list<int> doorIds);

    TestMultiTape<SoundId> sounds();

    TestMultiTape<std::string> movies();

    TestMultiTape<std::string> hudTextures();

    /**
     * Return a tape object of strings listing all the hints whenever a pop up message box was called.
     *
     * @return                          Tape object.
     */
    TestMultiTape<std::string> messageBoxes();

    /**
     * @return                          Tape of the parchment boxes that popups and message boxes are drawn on, in
     *                                  interface units.
     */
    TestMultiTape<Recti> popupBoxes();

    /**
     * Return a tape object of strings listing all the text drawn by GUIWindow::DrawText.
     * TODO(pskelton): Tape will be spammy as it is recording everything.
     * 
     * @return                          Tape object.
     */
    TestMultiTape<std::string> allGUIWindowsText();

    /**
     * Return a tape object of SpecialAttackTypes listing all the special attack attempts on the party.
     *
     * @return                          Tape object.
     */
    TestMultiTape<MonsterSpecialAttack> specialAttacks();

    /**
     * Return a tape object of UIMessageTypes listing all the UI messages processed by the engine.
     *
     * @return                          Tape object.
     */
    TestMultiTape<UIMessageType> uiMessages();

 private:
    TestController *_controller = nullptr;
};
