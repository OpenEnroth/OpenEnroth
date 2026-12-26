
#include <memory>
#include <string>

#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/AssetsManager.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Engine.h"
#include "Engine/mm7_data.h"

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"

#include "Library/Color/ColorTable.h"

#include "CalendarBookScreen.h"

static constexpr Color ui_book_calendar_title_color = colorTable.White;
static constexpr Color ui_book_calendar_time_color = colorTable.Tundora;
static constexpr Color ui_book_calendar_day_color = colorTable.Tundora;
static constexpr Color ui_book_calendar_month_color = colorTable.Tundora;
static constexpr Color ui_book_calendar_year_color = colorTable.Tundora;
static constexpr Color ui_book_calendar_moon_color = colorTable.Tundora;
static constexpr Color ui_book_calendar_location_color = colorTable.Tundora;

std::shared_ptr<GraphicsImage> ui_book_calendar_moon_new;
std::shared_ptr<GraphicsImage> ui_book_calendar_moon_4;
std::shared_ptr<GraphicsImage> ui_book_calendar_moon_2;
std::shared_ptr<GraphicsImage> ui_book_calendar_moon_2_2;
std::shared_ptr<GraphicsImage> ui_book_calendar_moon_full;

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
    ui_book_calendar_moon_new = assets->getIcon("moon_new");
    ui_book_calendar_moon_4 = assets->getIcon("moon_4");
    ui_book_calendar_moon_2 = assets->getIcon("moon_2");
    ui_book_calendar_moon_2_2 = assets->getIcon("moon_2");
    ui_book_calendar_moon_full = assets->getIcon("moon_ful");

    setTitle(std::string(localization->str(LSTR_TIME_IN_ERATHIA)), ui_book_calendar_title_color, Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));

    // Rows of a name, a colon and a value, in columns as wide as their text, centered on the parchment.
    GUIFont *font = assets->pFontBookCalendar.get();
    _rows.grid()->setColumn(0, {.stretch = 1});
    _rows.grid()->setColumn(4, {.stretch = 1});
    _rows.grid()->setColumnSpacing(6);
    _rows.grid()->setRowSpacing(font->GetHeight() - 6);
    std::array<LstrId, 6> names = {LSTR_TIME, LSTR_DAY_CAPITALIZED, LSTR_MONTH, LSTR_YEAR, LSTR_MOON, LSTR_LOCATION};
    std::array<Color, 6> colors = {ui_book_calendar_time_color, ui_book_calendar_day_color, ui_book_calendar_month_color,
                                   ui_book_calendar_year_color, ui_book_calendar_moon_color, ui_book_calendar_location_color};
    for (int i = 0; i < _names.size(); i++) {
        for (Label *label : {&_names[i], &_colons[i], &_values[i]}) {
            label->setFont(font);
            label->setColor(colors[i]);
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
