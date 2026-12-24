#include "FoodAndGoldCounters.h"

#include <cassert>
#include <string>

#include "Engine/Party.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

/**
 * @param value                         Food or gold.
 * @return                              The value in at most six characters, like the counters of the right column show
 *                                      it.
 */
static std::string toCompactString(int value) {
    std::string result = value < 1000000 ? fmt::format("{}", value) : fmt::format("{:.4g}M", value * 1e-6);
    assert(result.size() <= 6);
    return result;
}

FoodAndGoldCounters::FoodAndGoldCounters() {
    setBackgroundTransparentForMouseEvents(true);
    _food.setId("Game_Food");
    _gold.setId("Game_Gold");
    _food.setAlignment(LABEL_ALIGN_RIGHT);
    _gold.setAlignment(LABEL_ALIGN_RIGHT);
    // Each counter ends 5 pixels before the right end of its box, which for the gold is where the coins start.
    _food.setFixedWidth(77);
    _gold.setFixedWidth(46);
    addChild(&_food, {0, 0});
    addChild(&_gold, {87, 0});
    applySkin();
    ::gui()->updating().connect(this, [this] {
        _food.setText(toCompactString(pParty->GetFood()));
        _gold.setText(toCompactString(pParty->GetGold()));
    });
}

FoodAndGoldCounters::~FoodAndGoldCounters() = default;

void FoodAndGoldCounters::setFont(GUIFont *font) {
    _food.setFont(font);
    _gold.setFont(font);
    setFixedSize({144, font->GetHeight()});
}

void FoodAndGoldCounters::applySkin() {
    _food.setColor(uGameUIFontMain, uGameUIFontShadow);
    _gold.setColor(uGameUIFontMain, uGameUIFontShadow);
}
