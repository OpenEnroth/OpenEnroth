#include "GUI/UI/Houses/Jail.h"

#include <string>

#include "Engine/Localization.h"

void GUIWindow_Jail::buildPage(HousePage *page) {
    page->addText([] { return std::string(localization->str(LSTR_FOR_YOUR_NUMEROUS_CRIMES_AND_EVIL_DEEDS)); }, colorTable.PaleCanary);
}
