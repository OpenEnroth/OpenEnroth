#pragma once

#include "Engine/Data/SoundEnums.h"

class Button;

/**
 * Gives a button the sound of its press.
 *
 * @param button                        Button that plays the sound whenever it starts to show pressed.
 * @param sound                         Sound to play.
 */
void addPressSound(Button *button, SoundId sound = SOUND_StartMainChoice02);
