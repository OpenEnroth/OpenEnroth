#include "Temple.h"

#include <cassert>
#include <optional>
#include <string>
#include <vector>

#include "GUI/UI/UIStatusBar.h"

#include "Engine/Localization.h"
#include "Engine/PriceCalculator.h"
#include "Engine/LocationInfo.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Party.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Engine.h"

#include "Media/Audio/AudioPlayer.h"

std::optional<HouseNotice> GUIWindow_Temple::proprietorNotice(const HousePage &page) const {
    if (page.dialogue() == DIALOGUE_MAIN)
        return std::nullopt; // The temple also heals those who can't act.
    return GUIWindow_House::proprietorNotice(page);
}

std::optional<std::string> GUIWindow_Temple::proprietorTopicText(DialogueId topic) const {
    if (topic == DIALOGUE_TEMPLE_HEAL) {
        if (!pParty->hasActiveCharacter() || !isPlayerHealableByTemple(pParty->activeCharacter()))
            return std::nullopt;
        int price = PriceCalculator::templeHealingCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()].fPriceMultiplier);
        return fmt::format("{} {} {}", localization->str(LSTR_HEAL), price, localization->str(LSTR_GOLD));
    }
    if (topic == DIALOGUE_TEMPLE_DONATE)
        return localization->str(LSTR_DONATE);
    return GUIWindow_House::proprietorTopicText(topic);
}

void GUIWindow_Temple::heal() {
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

void GUIWindow_Temple::donate() {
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

GUIWindow_Temple::GUIWindow_Temple(HouseId houseId) : GUIWindow_House(houseId) {
    _templeSpellCounter.resize(pParty->pCharacters.size());
    std::fill(_templeSpellCounter.begin(), _templeSpellCounter.end(), 0);
}

TopicResult GUIWindow_Temple::houseDialogueOptionSelected(DialogueId option) {
    if (option == DIALOGUE_TEMPLE_HEAL) {
        heal();
    } else if (option == DIALOGUE_TEMPLE_DONATE) {
        donate();
    } else {
        return GUIWindow_House::houseDialogueOptionSelected(option);
    }
    return TOPIC_ACTED;
}

void GUIWindow_Temple::buildPage(HousePage *page) {
    if (page->dialogue() == DIALOGUE_MAIN) {
        addTopics(page, {DIALOGUE_TEMPLE_HEAL, DIALOGUE_TEMPLE_DONATE, DIALOGUE_LEARN_SKILLS}, colorTable.PaleCanary);
    } else if (page->dialogue() == DIALOGUE_LEARN_SKILLS) {
        addSkills(page, {DIALOGUE_LEARN_UNARMED, DIALOGUE_LEARN_DODGE, DIALOGUE_LEARN_MERCHANT}, colorTable.PaleCanary);
    } else {
        GUIWindow_House::buildPage(page);
    }
}

void GUIWindow_Temple::playHouseGoodbyeSpeech() {
    playHouseSound(houseId(), HOUSE_SOUND_TEMPLE_GOODBYE);
}

bool GUIWindow_Temple::isPlayerHealableByTemple(const Character &player) const {
    if (player.health >= player.GetMaxHealth() && player.mana >= player.GetMaxMana() && player.GetMajorConditionIdx() == CONDITION_GOOD) {
        // fully healthy
        return false;
    } else if (player.GetMajorConditionIdx() == CONDITION_ZOMBIE) {
        // zombie cant be healed at these tmeples
        return !isEvilTemple();
    }

    return true;
}

bool GUIWindow_Temple::isEvilTemple() const {
    return houseId() == HOUSE_TEMPLE_DEYJA || houseId() == HOUSE_TEMPLE_PIT || houseId() == HOUSE_TEMPLE_MOUNT_NIGHON;
}
