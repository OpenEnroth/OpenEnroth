#include "AbstractSlider.h"

#include <algorithm>

AbstractSlider::AbstractSlider() = default;
AbstractSlider::~AbstractSlider() = default;

void AbstractSlider::setMaximum(int maximum) {
    _maximum = std::max(0, maximum);
    _value = std::clamp(_value, 0, _maximum);
}

void AbstractSlider::setValue(int value) {
    _value = std::clamp(value, 0, _maximum);
}

void AbstractSlider::stepBy(int steps) {
    changeValue(_value + steps);
}

void AbstractSlider::changeValue(int value) {
    value = std::clamp(value, 0, _maximum);
    if (value == _value)
        return;
    _value = value;
    defer([this, value] { _valueChanged.emit(value); });
}
