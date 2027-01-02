#include "PressSound.h"

#include "GUI/Toolkit/Button.h"

#include "Media/Audio/AudioPlayer.h"

void addPressSound(Button *button, SoundId sound) {
    button->pressed().connect(button, [sound] { pAudioPlayer->playUISound(sound); });
}
