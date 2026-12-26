#include "TempleScreen.h"

#include <cassert>
#include <optional>
#include <string>
#include <vector>

#include "Engine/Data/HouseEnums.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Localization.h"
#include "Engine/LocationInfo.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Spells/CastSpellInfo.h"

#include "GUI/GUIDialogues.h"
#include "GUI/Widgets/StatusBar.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Color/ColorTable.h"

std::optional<HouseNotice> TempleScreen::proprietorNotice(const HousePageWidget &page) const {
    if (page.dialogue() == DIALOGUE_MAIN)
        return std::nullopt; // The temple also heals those who can't act.
    return HouseScreen::proprietorNotice(page);
}

std::optional<std::string> TempleScreen::proprietorTopicText(DialogueId topic) const {
    if (topic == DIALOGUE_TEMPLE_HEAL) {
        if (!pParty->hasActiveCharacter() || !isPlayerHealableByTemple(pParty->activeCharacter()))
            return std::nullopt;
        int price = PriceCalculator::templeHealingCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()].fPriceMultiplier);
        return fmt::format("{} {} {}", localization->str(LSTR_HEAL), price, localization->str(LSTR_GOLD));
    }
    if (topic == DIALOGUE_TEMPLE_DONATE)
        return localization->str(LSTR_DONATE);
    return HouseScreen::proprietorTopicText(topic);
}

void TempleScreen::heal() {
    Character &character = pParty->activeCharacter();
    assert(isPlayerHealableByTemple(character));
    int price = PriceCalculator::templeHealingCostForPlayer(&character, houseTable[houseId()].fPriceMultiplier);
    if (pParty->GetGold() < price) {
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
        playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
        return;
    }

    bool keepZombie = isEvilTemple() && character.IsZombie();
    bool makeZombie = isEvilTemple() && !keepZombie && character.classType != CLASS_LICH &&
                      character.conditions.hasAny({CONDITION_ERADICATED, CONDITION_PETRIFIED, CONDITION_DEAD});

    for (Condition condition : allConditions())
        if (condition != CONDITION_ZOMBIE || !keepZombie)
            character.resetCondition(condition);
    if (makeZombie)
        character.SetCondition(CONDITION_ZOMBIE, 0);
    pParty->TakeGold(price);
    character.health = character.GetMaxHealth();
    character.mana = character.GetMaxMana();
    pAudioPlayer->playExclusiveSound(SOUND_heal);
    character.playReaction(SPEECH_TEMPLE_HEAL);
}

void TempleScreen::donate() {
    int price = houseTable[houseId()].fPriceMultiplier;
    if (pParty->GetGold() >= price) {
        pParty->TakeGold(price);
        LocationInfo *ddm = &currentLocationInfo();

        if (ddm->reputation > -5)
            ddm->reputation -= 1;
        int day = pParty->uCurrentDayOfMonth % 7;
        int counter = _templeSpellCounter[pParty->activeCharacterIndex()] % 7;
        if (counter == day) {
            if (ddm->reputation <= -5)
                pushTempleSpell(SPELL_AIR_WIZARD_EYE);
            if (ddm->reputation <= -10)
                pushTempleSpell(SPELL_SPIRIT_PRESERVATION);
            if (ddm->reputation <= -15)
                pushTempleSpell(SPELL_BODY_PROTECTION_FROM_MAGIC);
            if (ddm->reputation <= -20)
                pushTempleSpell(SPELL_LIGHT_HOUR_OF_POWER);
            if (ddm->reputation <= -25)
                pushTempleSpell(SPELL_LIGHT_DAY_OF_PROTECTION);
        }
        _templeSpellCounter[pParty->activeCharacterIndex()]++;
        pParty->activeCharacter().playReaction(SPEECH_TEMPLE_DONATE);
        engine->_statusBar->setEvent(LSTR_THANK_YOU);
    } else {
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
    }
}

TempleScreen::TempleScreen(HouseId houseId) : HouseScreen(houseId) {
    _templeSpellCounter.resize(pParty->pCharacters.size());
    std::fill(_templeSpellCounter.begin(), _templeSpellCounter.end(), 0);
    keepCharacterActive();
}

TopicResult TempleScreen::houseDialogueOptionSelected(DialogueId topic) {
    if (topic == DIALOGUE_TEMPLE_HEAL) {
        heal();
    } else if (topic == DIALOGUE_TEMPLE_DONATE) {
        donate();
    } else {
        return HouseScreen::houseDialogueOptionSelected(topic);
    }
    return TOPIC_ACTED;
}

void TempleScreen::buildPage(HousePageWidget *page) {
    if (page->dialogue() == DIALOGUE_MAIN) {
        addTopics(page, {DIALOGUE_TEMPLE_HEAL, DIALOGUE_TEMPLE_DONATE, DIALOGUE_LEARN_SKILLS}, colorTable.PaleCanary);
    } else if (page->dialogue() == DIALOGUE_LEARN_SKILLS) {
        addSkills(page, {DIALOGUE_LEARN_UNARMED, DIALOGUE_LEARN_DODGE, DIALOGUE_LEARN_MERCHANT}, colorTable.PaleCanary);
    } else {
        HouseScreen::buildPage(page);
    }
}

void TempleScreen::playHouseGoodbyeSpeech() {
    playHouseSound(houseId(), HOUSE_SOUND_TEMPLE_GOODBYE);
}

bool TempleScreen::isPlayerHealableByTemple(const Character &player) const {
    if (player.health >= player.GetMaxHealth() && player.mana >= player.GetMaxMana() && player.GetMajorConditionIdx() == CONDITION_GOOD) {
        // fully healthy
        return false;
    } else if (player.GetMajorConditionIdx() == CONDITION_ZOMBIE) {
        // zombie cant be healed at these tmeples
        return !isEvilTemple();
    }

    return true;
}

bool TempleScreen::isEvilTemple() const {
    return houseId() == HOUSE_TEMPLE_DEYJA || houseId() == HOUSE_TEMPLE_PIT || houseId() == HOUSE_TEMPLE_MOUNT_NIGHON;
}
