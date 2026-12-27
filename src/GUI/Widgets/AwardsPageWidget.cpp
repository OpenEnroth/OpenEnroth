#include "AwardsPageWidget.h"

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Data/AwardEnumFunctions.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Character.h"
#include "Engine/Party.h"
#include "Engine/Tables/AwardTable.h"

#include "GUI/GUIFont.h"

#include "Library/Color/ColorTable.h"

#include "Media/Audio/AudioPlayer.h"

#include "InterfaceColors.h"

static constexpr std::array<Color, 6> AWARD_COLORS = {{colorTable.Magenta, colorTable.Malibu, colorTable.MoonRaker, colorTable.ScreaminGreen, colorTable.Canary, colorTable.Mimosa}};
static constexpr Recti AWARDS_BOX = {11, 39, 410, 263};
static constexpr int AWARD_SPACING = 2; // Between two awards.

static std::string awardText(AwardId award) {
    std::string str;

    // TODO(captainurist): fmt can throw
    switch (award) {
    case AWARD_ARENA_PAGE_WINS:
        str = fmt::sprintf(pAwards[award].pText, pParty->uNumArenaWins[ARENA_LEVEL_PAGE]);
        break;
    case AWARD_ARENA_SQUIRE_WINS:
        str = fmt::sprintf(pAwards[award].pText, pParty->uNumArenaWins[ARENA_LEVEL_SQUIRE]);
        break;
    case AWARD_ARENA_KNIGHT_WINS:
        str = fmt::sprintf(pAwards[award].pText, pParty->uNumArenaWins[ARENA_LEVEL_KNIGHT]);
        break;
    case AWARD_ARENA_LORD_WINS:
        str = fmt::sprintf(pAwards[award].pText, pParty->uNumArenaWins[ARENA_LEVEL_LORD]);
        break;
    case AWARD_ARCOMAGE_WINS:
        str = fmt::sprintf(pAwards[award].pText, pParty->uNumArcomageWins);
        break;
    case AWARD_ARCOMAGE_LOSES:
        str = fmt::sprintf(pAwards[award].pText, pParty->uNumArcomageLoses);
        break;
    case AWARD_DEATHS:
        str = fmt::sprintf(pAwards[award].pText, pParty->uNumDeaths);
        break;
    case AWARD_BOUNTIES_COLLECTED:
        str = fmt::sprintf(pAwards[award].pText, pParty->uNumBountiesCollected);
        break;
    case AWARD_FINE:
        str = fmt::sprintf(pAwards[award].pText, pParty->uFine);
        break;
    case AWARD_PRISON_TERMS:
        str = fmt::sprintf(pAwards[award].pText, pParty->uNumPrisonTerms); // NOLINT: this is not ::sprintf.
        break;
    default:
        break;
    }

    if (str.empty())
        str = std::string(pAwards[award].pText);

    return str;
}

AwardsPageWidget::AwardsPageWidget() : CharacterPageWidget(assets->getIcon("fr_award")) {
    addHeaderLabel(&_title, LABEL_ALIGN_LEFT);

    _list.grid()->setMargins({TEXT_INSET, TEXT_INSET, TEXT_INSET, TEXT_INSET});
    _list.grid()->setRowSpacing(AWARD_SPACING);
    _area.setId("CharacterScreen_AwardsArea");
    _area.setWidget(&_list);
    _area.setLineStep(assets->pFontArrus->GetHeight(), AWARD_SPACING);
    addChild(&_area, AWARDS_BOX);

    ScrollBar *scrollBar = _area.scrollBar();
    scrollBar->setId("CharacterScreen_AwardsScroll");
    scrollBar->setTrack({2, 16, 16, 232});
    scrollBar->setThumb(assets->getIcon("con_x"), {-1, 3}, 211);
    scrollBar->setArrows(assets->getIcon("ar_up_up")->size(), assets->getIcon("ar_up_dn"), {-2, -16}, assets->getIcon("ar_dn_dn"), {-2, 230}); // The arrows win the rows they share with the track.
    scrollBar->arrowPressed().connect(this, [] { pAudioPlayer->playUISound(SOUND_StartMainChoice02); });
    addChild(scrollBar, {430, 38});
}

AwardsPageWidget::~AwardsPageWidget() = default;

void AwardsPageWidget::setCharacter(const Character *character) {
    if (_character == character)
        return;
    _character = character;
    _title.setText(fmt::format("{} {::}{}", localization->str(LSTR_AWARDS_FOR), ui_character_header_text_color.tag(),
                               NameAndTitle(character->name, character->classType)));
    _area.scrollBar()->setValue(0);

    std::vector<AwardId> awards;
    for (AwardId award : allAwards())
        if (character->_achievedAwardsBits[award] && !pAwards[award].pText.empty())
            awards.push_back(award);
    std::ranges::stable_sort(awards, std::less{}, [](AwardId award) { return pAwards[award].uPriority; });

    for (std::unique_ptr<Label> &label : _awards)
        _list.removeChild(label.get());
    _awards.clear();
    for (int i = 0; i < awards.size(); i++) {
        Label *label = _awards.emplace_back(std::make_unique<Label>()).get();
        label->setFont(assets->pFontArrus.get());
        label->setWordWrap(true);
        label->setColor(AWARD_COLORS[pAwards[awards[i]].uPriority % 6]);
        label->setText(awardText(awards[i]));
        _list.addChild(label, i, 0);
    }
}
