#include "MercenaryGuildScreen.h"

#include "Engine/Engine.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"

#include "GUI/GUIDialogues.h"
#include "GUI/Widgets/StatusBar.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Color/ColorTable.h"

#include "OpenScreens.h"

std::array<AwardId, 49> word_4F0754;

void MercenaryGuildScreen::buildPage(HousePageWidget *page) {
    if (page->dialogue() == DIALOGUE_MAIN) {
        addSkills(page, {}, colorTable.PaleCanary);
    } else {
        HouseScreen::buildPage(page);
    }
}

std::optional<HouseNotice> MercenaryGuildScreen::proprietorNotice(const HousePageWidget &page) const {
    if (pParty->hasActiveCharacter() && !isMember())
        return HouseNotice(pNPCTopics[171].pText, colorTable.PaleCanary); // 171 looks like Mercenary Stronghold message from NPCNews.txt in MM6
    if (std::optional<HouseNotice> result = HouseScreen::proprietorNotice(page))
        return result;
    return offersTopics(page) ? std::nullopt : std::optional(nothingToLearnNotice());
}

TopicResult MercenaryGuildScreen::houseDialogueOptionSelected(DialogueId topic) {
    /**
     * archiving this code just in case
     * I believe it is 250 gold cost for mercenary guild from mm6 and 100 for all other skill-learning house types in mm6
     * but they aren't used in mm7, so I'm gonna assume 250 gold cost in price calculator
     *
     *  int v32 = (uint8_t)(((houseTable[window_SpeakInHouse->houseId()].uType != BuildingType_MercenaryGuild) - 1) & 0x96) + 100;
     *  int v3 = (int64_t)((double)v32 * houseTable[window_SpeakInHouse->houseId()].fPriceMultiplier);
     *  pPrice = v3 * (100 - PriceCalculator::playerMerchant(&pParty->activeCharacter())) / 100;
     *  if (pPrice < v3 / 3) pPrice = v3 / 3;
     */
    int pPrice = PriceCalculator::skillLearningCostForPlayer(&pParty->activeCharacter(), houseTable[window_SpeakInHouse->houseId()]);

    if (canCharacterAct()) {
        assert(false);  // what type of house that even is?
        // pSkillAvailabilityPerClass[8 + v58->uClass][4 + v23]
        // or
        // skillMaxMasteryPerClass[v58->uClass][v23 - 36]
        // or
        // skillMaxMasteryPerClass[v58->uClass - 1][v23 +
        // 1]
        assert(false);  // whacky condition - fix
        short *v6 = nullptr;
        if (false) {
            // TODO(captainurist): #mm6 this is MM6 legacy, and this decompiled code doesn't look sane.
            //                     Reimplement properly once we get to MM6.
            // if ( !*(&byte_4ED94C[37 * v1->uClass / 3] + dword_F8B19C)
            //|| (v6 = (short *)(&pParty->activeCharacter()._stats[ATTRIBUTE_INTELLIGENCE] + _currentDialogue),
            //    *(short *)v6))
            pAudioPlayer->playUISound(SOUND_error);
        } else {
            int  v27;
            if (pParty->GetGold() < pPrice) {
                engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
                v27 = 4;
            } else {
                pParty->TakeGold(pPrice);
                *(short *)v6 = 1;
                v27 = 2;
            }
            playHouseSound(houseId(), HouseSoundType(v27));
        }
    }
    return TOPIC_ACTED;
}

bool MercenaryGuildScreen::isMember() const {
    return pParty->activeCharacter()._achievedAwardsBits[word_4F0754[2 * std::to_underlying(houseId())]];
}
