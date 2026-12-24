#include "HintArea.h"

#include <string>
#include <utility>

HintArea::HintArea(Sizei size, std::function<std::string()> hintFunction) {
    setMinSize(size);
    setHintFunction(std::move(hintFunction));
}
