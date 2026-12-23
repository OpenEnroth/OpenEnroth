#include "PartyCreationScreen.h"

#include "Media/Audio/AudioPlayer.h"

bool PartyCreationScreen::keyPressEvent(const WidgetKeyEvent &event) {
    if (!CanvasPanel::keyPressEvent(event))
        return false;
    if (event.matches(INPUT_ACTION_DIALOG_LEFT) || event.matches(INPUT_ACTION_DIALOG_RIGHT))
        pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
    return true;
}
