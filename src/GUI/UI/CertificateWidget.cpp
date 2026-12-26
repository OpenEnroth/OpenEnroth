#include "CertificateWidget.h"

#include <algorithm>
#include <cassert>
#include <string>

#include "Engine/EngineGlobals.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIFont.h"

#include "Core/Time/Time.h"

static constexpr Sizei TEXT_FRAME_SIZE(469, 338); // Of vanilla's frame around the text, the score line goes below it.

CertificateWidget::CertificateWidget() {
    _font = GUIFont::LoadFont("endgame.fnt");
    int height = _font->GetHeight();
    setFixedSize({TEXT_FRAME_SIZE.w, TEXT_FRAME_SIZE.h + height});

    Duration playTime = pParty->GetPlayingTime() - gameStartingTime;
    int totalDays = std::max(1, playTime.days());
    LongCivilDuration duration = playTime.toLongCivilDuration();
    uint64_t experience = 0;
    for (const Character &character : pParty->pCharacters)
        experience += character.experience;

    assert(pParty->isPartyGood() || pParty->isPartyEvil());
    std::string ending = localization->str(pParty->isPartyGood() ? LSTR_GOOD_ENDING : LSTR_EVIL_ENDING);
    std::array<std::string, 8> texts = {
        localization->str(LSTR_CONGRATULATIONS),
        "", "", "", "",
        _font->WrapText(ending, TEXT_FRAME_SIZE.w, 12),
        fmt::format("{} {} {}, {} {}, {} {} ", localization->str(LSTR_TOTAL_TIME),
                    duration.years, localization->str(duration.years != 1 ? LSTR_YEARS : LSTR_YEAR),
                    duration.months, localization->str(duration.months != 1 ? LSTR_MONTHS : LSTR_MONTH),
                    duration.days, localization->str(duration.days != 1 ? LSTR_DAYS : LSTR_DAY_CAPITALIZED)),
        localization->format(LSTR_YOUR_SCORE_LU, static_cast<uint64_t>(static_cast<int64_t>(experience) / totalDays))
    };
    std::array<int, 8> rows = {35, 0, 0, 0, 0, 5 * (height + 11), TEXT_FRAME_SIZE.h - 2 * height - 5, TEXT_FRAME_SIZE.h};
    for (int i = 0; i < 4; i++) {
        const Character &character = pParty->pCharacters[i];
        texts[i + 1] = localization->format(LSTR_S_THE_LEVEL_U_S, character.name, character.GetBaseLevel(),
                                            localization->className(character.classType));
        rows[i + 1] = i * (height - 2) + height + 46;
    }

    for (int i = 0; i < _lines.size(); i++) {
        Label &line = _lines[i];
        line.setFont(_font.get());
        line.setColor(colorTable.Black);
        line.setWordWrap(true);
        line.setFixedWidth(TEXT_FRAME_SIZE.w - 1);
        line.setAlignment(LABEL_ALIGN_CENTER);
        line.setText(texts[i]);
        addChild(&line, {1, rows[i]});
    }
    _lines[5].setLineSpacing(0); // Vanilla sets the ending with no space taken out between lines.
}

CertificateWidget::~CertificateWidget() = default;
