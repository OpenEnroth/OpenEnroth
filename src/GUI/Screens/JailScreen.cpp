
#include <string>

#include "Engine/Localization.h"

#include "Library/Color/ColorTable.h"

#include "JailScreen.h"

void JailScreen::buildPage(HousePageWidget *page) {
    page->addText([] { return std::string(localization->str(LSTR_FOR_YOUR_NUMEROUS_CRIMES_AND_EVIL_DEEDS)); }, colorTable.PaleCanary);
}
