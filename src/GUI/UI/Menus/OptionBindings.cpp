#include "OptionBindings.h"

#include <cassert>

#include "Engine/Objects/Actor.h"

#include "GUI/Screen/Screen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Slider.h"

void bindToggle(Screen *screen, Button *button, ConfigEntry<bool> &option) {
    button->setChecked(option.value());
    option.changed().connect(screen, [button, &option] { button->setChecked(option.value()); });
    button->clicked().connect(screen, [&option] { option.toggle(); });
}

void bindSlider(Screen *screen, Slider *slider, ConfigEntry<int> &option) {
    slider->setValue(option.value());
    option.changed().connect(screen, [slider, &option] { slider->setValue(option.value()); });
    slider->valueEdited().connect(screen, [slider, &option] { option.setValue(slider->value()); });
}
