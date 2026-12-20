#include "HintArea.h"

#include <string>
#include <utility>

HintArea::HintArea(Sizei size, std::function<std::string()> hintFunction) {
    setSize(size);
    setHintFunction(std::move(hintFunction));
}

void HintArea::setSize(Sizei size) {
    box().setFixedSize(size);
}
