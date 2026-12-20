#include "CertificateText.h"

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

CertificateText::CertificateText() {
    _font = GUIFont::LoadFont("endgame.fnt");
    int height = _font->GetHeight();
    setSize({CERTIFICATE_TEXT_FRAME.w, CERTIFICATE_TEXT_FRAME.h + height});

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
        _font->WrapText(ending, CERTIFICATE_TEXT_FRAME.w, 12),
        fmt::format("{} {} {}, {} {}, {} {} ", localization->str(LSTR_TOTAL_TIME),
                    duration.years, localization->str(duration.years != 1 ? LSTR_YEARS : LSTR_YEAR),
                    duration.months, localization->str(duration.months != 1 ? LSTR_MONTHS : LSTR_MONTH),
                    duration.days, localization->str(duration.days != 1 ? LSTR_DAYS : LSTR_DAY_CAPITALIZED)),
        localization->format(LSTR_YOUR_SCORE_LU, static_cast<uint64_t>(static_cast<int64_t>(experience) / totalDays))
    };
    std::array<int, 8> rows = {35, 0, 0, 0, 0, 5 * (height + 11), CERTIFICATE_TEXT_FRAME.h - 2 * height - 5, CERTIFICATE_TEXT_FRAME.h};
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
        line.setFixedWidth(CERTIFICATE_TEXT_FRAME.w - 1);
        line.setAlignment(LABEL_ALIGN_CENTER);
        line.setText(texts[i]);
        addChild(&line, {1, rows[i]});
    }
    _lines[5].setLineSpacing(0); // Vanilla sets the ending with no space taken out between lines.
}

CertificateText::~CertificateText() = default;
