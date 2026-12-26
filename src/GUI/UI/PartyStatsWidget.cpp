#include "PartyStatsWidget.h"

#include "Media/Audio/AudioPlayer.h"

bool PartyStatsWidget::keyPressEvent(const PlatformKeyEvent *event) {
    int column = currentIndex() / columnRows();
    if (!ListWidget::keyPressEvent(event))
        return false;
    if (currentIndex() / columnRows() != column)
        pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
    return true;
}
