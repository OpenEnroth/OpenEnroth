#include "CommonTapeRecorder.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <string>
#include <vector>

#include "Engine/Objects/Character.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/NPC.h"
#include "Engine/GUIDialogues.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Indoor.h"

#include "GUI/GUIEnums.h"
#include "GUI/Screens/BookScreen.h"
#include "GUI/Screens/CharacterScreen.h"
#include "GUI/Screens/HouseScreen.h"
#include "GUI/Screens/DialogueScreen.h"
#include "GUI/Screens/OpenScreens.h"
#include "GUI/Widgets/StatusBar.h"

#include "Utility/String/Ascii.h"

static DoorState doorStateById(int doorId) {
    auto door = std::ranges::find(pIndoor->doors, doorId, &BLVDoor::doorId);
    assert(door != pIndoor->doors.end());
    return door->state;
}

CommonTapeRecorder::CommonTapeRecorder(TestController *controller) : _controller(controller) {
    assert(controller);
}

TestTape<int64_t> CommonTapeRecorder::totalExperience() {
    return custom([] {
        int64_t result = 0;
        for (const Character &character : pParty->pCharacters)
            result += character.experience;
        return result;
    });
}

TestTape<int> CommonTapeRecorder::totalHp() {
    return custom([] {
        int result = 0;
        for (const Character &character : pParty->pCharacters)
            result += character.health;
        return result;
    });
}

TestTape<int> CommonTapeRecorder::totalItemCount() {
    return custom([] {
        int result = 0;
        for (const Character &character : pParty->pCharacters)
            result += character.inventory.size();
        if (pParty->pPickedItem.itemId != ITEM_NULL)
            result++;
        return result;
    });
}

TestTape<int> CommonTapeRecorder::totalItemCount(ItemId itemId) {
    return custom([itemId] {
        int result = 0;
        for (const Character &character : pParty->pCharacters)
            result += std::ranges::distance(character.inventory.entries(itemId));
        result += pParty->pPickedItem.itemId == itemId;
        return result;
    });
}

TestTape<int> CommonTapeRecorder::totalItemCount(ItemType itemType) {
    return custom([itemType] {
        int result = 0;
        for (const Character &character : pParty->pCharacters)
            for (InventoryConstEntry item : character.inventory.entries())
                result += item->type() == itemType;
        result += pParty->pPickedItem.type() == itemType;
        return result;
    });
}

TestTape<int> CommonTapeRecorder::totalHirelings() {
    return custom([] {
        FlatHirelings hirelings;
        hirelings.Prepare();
        return static_cast<int>(hirelings.Size());
    });
}

TestTape<bool> CommonTapeRecorder::hasItem(ItemId itemId) {
    return custom([itemId] { return pParty->hasItem(itemId); });
}

TestTape<ItemId> CommonTapeRecorder::heldItem() {
    return custom([] { return pParty->pPickedItem.itemId; });
}

TestTape<int> CommonTapeRecorder::gold() {
    return custom([] { return pParty->GetGold(); });
}

TestTape<int> CommonTapeRecorder::food() {
    return custom([] { return pParty->GetFood(); });
}

TestTape<int> CommonTapeRecorder::reputation() {
    return custom([] { return pParty->GetPartyReputation(); });
}

TestTape<int> CommonTapeRecorder::deaths() {
    return custom([] { return pParty->uNumDeaths; });
}

TestTape<MapId> CommonTapeRecorder::map() {
    return custom([] { return engine->_currentLoadedMapId; });
}

TestTape<ScreenType> CommonTapeRecorder::screen() {
    return custom([] { return currentScreenType(); });
}

TestTape<BookType> CommonTapeRecorder::book() {
    return custom([] { return currentBook(); });
}

TestTape<CharacterPage> CommonTapeRecorder::characterScreenPage() {
    return custom([] { return characterScreen() ? characterScreen()->shownPage() : CHARACTER_PAGE_NONE; });
}

TestTape<std::string> CommonTapeRecorder::statusBar() {
    return custom([] { return engine->_statusBar->get(); });
}

TestTape<DialogueId> CommonTapeRecorder::dialogueType() {
    return custom([] {
        if (DialogueScreen *dlg = dynamic_cast<DialogueScreen*>(pDialogueWindow.get())) {
            return dlg->displayedDialogueType();
        } else if (HouseScreen *dlg = dynamic_cast<HouseScreen*>(window_SpeakInHouse.get())) {
            return dlg->currentDialogue();
        } else {
            return DIALOGUE_NULL;
        }
    });
}

TestTape<Time> CommonTapeRecorder::time() {
    return custom([] { return pParty->GetPlayingTime(); });
}

TestTape<bool> CommonTapeRecorder::turnBasedMode() {
    return custom([] { return pParty->bTurnBasedModeOn; });
}

TestTape<int> CommonTapeRecorder::mapItemCount() {
    return custom([] {
        return static_cast<int>(std::ranges::count_if(pSpriteObjects, [] (const SpriteObject &object) {
            return object.uObjectDescID != 0 && object.containing_item.itemId != ITEM_NULL;
        }));
    });
}

TestTape<int> CommonTapeRecorder::mapItemCount(ItemId itemId) {
    return custom([itemId] {
        return static_cast<int>(std::ranges::count_if(pSpriteObjects, [itemId] (const SpriteObject &object) {
            return object.uObjectDescID != 0 && object.containing_item.itemId == itemId;
        }));
    });
}

TestTape<HouseId> CommonTapeRecorder::house() {
    return custom([] {
        return window_SpeakInHouse ? window_SpeakInHouse->houseId() : HOUSE_INVALID;
    });
}

TestMultiTape<SpriteId> CommonTapeRecorder::sprites() {
    return custom([] {
        AccessibleVector<SpriteId> result;
        for (const SpriteObject &sprite : pSpriteObjects)
            if (sprite.uObjectDescID != 0)
                result.push_back(sprite.spriteId);
        return result;
    });
}

TestTape<int> CommonTapeRecorder::activeCharacterIndex() {
    return custom([] { return pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1; });
}

TestTape<bool> CommonTapeRecorder::questBit(QuestBit bit) {
    return custom([bit] { return !!pParty->_questBits[bit]; });
}

TestTape<DoorState> CommonTapeRecorder::doorState(int doorId) {
    return custom([doorId] { return doorStateById(doorId); });
}

TestMultiTape<DoorState> CommonTapeRecorder::doorStates(std::initializer_list<int> doorIds) {
    return custom([doorIds = std::vector(doorIds)] {
        AccessibleVector<DoorState> result;
        for (int doorId : doorIds)
            result.push_back(doorStateById(doorId));
        return result;
    });
}

TestMultiTape<SoundId> CommonTapeRecorder::sounds() {
    return _controller->recordFunctionTape<SoundId>(CALL_PLAY_SOUND);
}

TestMultiTape<std::string> CommonTapeRecorder::movies() {
    return _controller->recordFunctionTape<std::string>(CALL_PLAY_MOVIE);
}

TestMultiTape<std::string> CommonTapeRecorder::hudTextures() {
    return _controller->recordFunctionTape<std::string>(CALL_DRAW_2D_TEXTURE);
}

TestMultiTape<std::string> CommonTapeRecorder::messageBoxes() {
    return _controller->recordFunctionTape<std::string>(CALL_DRAW_MESSAGE_BOX);
}

TestMultiTape<Recti> CommonTapeRecorder::popupBoxes() {
    return _controller->recordFunctionTape<Recti>(CALL_DRAW_POPUP_BOX);
}

TestMultiTape<std::string> CommonTapeRecorder::allGUIWindowsText() {
    return _controller->recordFunctionTape<std::string>(CALL_GUIWINDOW_DRAWTEXT);
}

TestMultiTape<MonsterSpecialAttack> CommonTapeRecorder::specialAttacks() {
    return _controller->recordFunctionTape<MonsterSpecialAttack>(CALL_SPECIAL_ATTACK);
}
