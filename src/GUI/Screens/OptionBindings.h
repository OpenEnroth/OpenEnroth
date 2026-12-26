#pragma once

#include "Library/Config/ConfigEntry.h"

class Button;
class Screen;
class Slider;

/**
 * Keeps a button checked while a config option is on, and makes its clicks toggle the option.
 *
 * @param screen                        Screen of the button, the receiver of the connections.
 * @param button                        Button to bind.
 * @param option                        Option to bind it to.
 */
void bindToggle(Screen *screen, Button *button, ConfigEntry<bool> &option);

/**
 * Keeps a slider at the value of a config option, and the option at the value the player sets.
 *
 * @param screen                        Screen of the slider, the receiver of the connections.
 * @param slider                        Slider to bind.
 * @param option                        Option to bind it to.
 */
void bindSlider(Screen *screen, Slider *slider, ConfigEntry<int> &option);
