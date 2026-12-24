#include "HintArea.h"

#include <string>
#include <utility>

HintArea::HintArea(Sizei size, std::function<std::string()> hintFunction) {
    setFixedSize(size);
    setHintFunction(std::move(hintFunction));
}
