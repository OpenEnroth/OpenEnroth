#include "LoadGameScreen.h"

#include <memory>
#include <optional>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"

#include "Media/Audio/AudioPlayer.h"

#include "SaveLoadScreen.h"

LoadGameScreen::LoadGameScreen(bool ingame) : SaveLoadScreen(SCREEN_LOADGAME, ingame) {
    _reading.setFont(assets->pFontSmallnum.get());
    _reading.setText(localization->str(LSTR_READING));
    _dialog.addChild(&_reading, {17, 191});
    _readTimer.timeout().connect(this, &LoadGameScreen::readSlots);
    _readTimer.startAfterPaint(); // Reading many saves takes a while.

    _slotList.slotDoubleClicked().connect(this, [this] { _saveLoad.click(); });
    _saveLoad.clicked().connect(this, [this] {
        if (!hasSelectedSlot())
            return;
        std::string fileName = selectedSlot().fileName;
        if (canLoadGame(fileName)) {
            _loadChosen.emit(fileName);
        } else {
            pAudioPlayer->playUISound(SOUND_error);
        }
    });
    updateWidgets();
}

void LoadGameScreen::readSlots() {
    _readTimer.stop();
    _reading.setVisible(false);
    setSlots(loadMenuSlots());
}

void LoadGameScreen::escape() {
    _closeRequested.emit();
}

void LoadGameScreen::quickLoad() {
    std::optional<std::string> fileName = findQuickSave();
    if (!fileName) {
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    _loadChosen.emit(*fileName);
}
