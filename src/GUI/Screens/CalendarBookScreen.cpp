#include "CalendarBookScreen.h"

#include <array>
#include <string>

#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/AssetsManager.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Engine.h"

#include "Library/Color/ColorTable.h"

// 4E1B18
static std::array<int, 28> pDayMoonPhase = {
        0, 0, 0,
        1, 1, 1, 1,
        2, 2, 2,
        3, 3, 3, 3,
        4, 4, 4,
        3, 3, 3, 3,
        2, 2, 2,
        1, 1, 1, 1
};

/**
 * @offset 0x413D3C
 */
static std::string getDayPart(int hour) {
    assert(hour >= 0 && hour < 24);

    if (hour > 5 && hour < 20) {
        return localization->str(LSTR_DAY_CAPITALIZED);
    } else if (hour == 5) {
        return localization->str(LSTR_DAWN);
    } else if (hour == 20) {
        return localization->str(LSTR_DUSK);
    } else {
        return localization->str(LSTR_NIGHT);
    }
}

CalendarBookScreen::CalendarBookScreen() :
    BookScreen(BOOK_CALENDAR, assets->getIcon("sbdate-time")) {
    setTitle(std::string(localization->str(LSTR_TIME_IN_ERATHIA)), Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));

    // Rows of a name, a colon and a value, in columns as wide as their text, centered on the parchment.
    GUIFont *font = assets->pFontBookCalendar.get();
    _rows.grid()->setColumnStretch(0, 1);
    _rows.grid()->setColumnStretch(4, 1);
    _rows.grid()->setColumnSpacing(6);
    _rows.grid()->setRowSpacing(font->GetHeight() - 6);
    std::array<LstrId, 6> names = {LSTR_TIME, LSTR_DAY_CAPITALIZED, LSTR_MONTH, LSTR_YEAR, LSTR_MOON, LSTR_LOCATION};
    for (int i = 0; i < _names.size(); i++) {
        for (Label *label : {&_names[i], &_colons[i], &_values[i]}) {
            label->setFont(font);
            label->setColor(colorTable.Tundora);
        }
        _names[i].setText(std::string(localization->str(names[i])));
        _colons[i].setText(":");
        _rows.addChild(&_names[i], i, 1);
        _rows.addChild(&_colons[i], i, 2);
        _rows.addChild(&_values[i], i, 3);
    }
    view()->addChild(&_rows, Recti(BOOK_PARCHMENT.x, 55, BOOK_PARCHMENT.w, 0));

    CivilTime time = pParty->GetPlayingTime().toCivilTime();
    std::string mapName = "Unknown";
    if (engine->_currentLoadedMapId != MAP_INVALID)
        mapName = pMapTable->pInfos[engine->_currentLoadedMapId].name;

    _values[0].setText(fmt::format("{}:{:02} {} - {}", time.hourAmPm, time.minute, localization->amPm(time.isPm), getDayPart(time.hour)));
    _values[1].setText(fmt::format("{} - {}", time.day, localization->dayName(time.dayOfWeek - 1)));
    _values[2].setText(fmt::format("{} - {}", time.month, localization->monthName(time.month - 1)));
    _values[3].setText(std::to_string(time.year));
    _values[4].setText(std::string(localization->moonPhaseName(pDayMoonPhase[time.day - 1])));
    _values[5].setText(mapName);
}
