#include "Temple.h"

#include <cassert>
#include <string>
#include <vector>

#include "GUI/UI/UIStatusBar.h"
#include "GUI/GUIFont.h"

#include "Engine/Localization.h"
#include "Engine/PriceCalculator.h"
#include "Engine/LocationInfo.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Party.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Engine.h"

#include "Media/Audio/AudioPlayer.h"

bool GUIWindow_Temple::canPickTopic() const {
    return _currentDialogue == DIALOGUE_MAIN || GUIWindow_House::canPickTopic(); // The temple also heals those who can't act.
}

bool GUIWindow_Temple::isTopicOffered(DialogueId topic) const {
    if (topic == DIALOGUE_TEMPLE_HEAL)
        return pParty->hasActiveCharacter() && isPlayerHealableByTemple(pParty->activeCharacter());
    return GUIWindow_House::isTopicOffered(topic);
}

void GUIWindow_Temple::mainDialogue() {
    int price = PriceCalculator::templeHealingCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()].fPriceMultiplier);
    std::string healString = fmt::format("{} {} {}", localization->str(LSTR_HEAL), price, localization->str(LSTR_GOLD));
    std::vector<std::string> optionsText = {healString, localization->str(LSTR_DONATE), localization->str(LSTR_LEARN_SKILLS)};

    showOptions(optionsText, colorTable.PaleCanary);
}

void GUIWindow_Temple::heal() {
    Character &character = pParty->activeCharacter();
    assert(isPlayerHealableByTemple(character));
    int price = PriceCalculator::templeHealingCostForPlayer(&character, houseTable[houseId()].fPriceMultiplier);
    if (pParty->GetGold() < price) {
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
        playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
        defer([this] { goBack(); }, DEFERRED_CALL_INPUT);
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
    defer([this] { goBack(); }, DEFERRED_CALL_INPUT);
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
    defer([this] { goBack(); }, DEFERRED_CALL_INPUT);
}

GUIWindow_Temple::GUIWindow_Temple(HouseId houseId) : GUIWindow_House(houseId) {
    _templeSpellCounter.resize(pParty->pCharacters.size());
    std::fill(_templeSpellCounter.begin(), _templeSpellCounter.end(), 0);
}

void GUIWindow_Temple::houseDialogueOptionSelected(DialogueId option) {
    if (option == DIALOGUE_TEMPLE_HEAL && !isPlayerHealableByTemple(pParty->activeCharacter()))
        return; // Vanilla MM7 ignores the click and stays on the main topics.
    _currentDialogue = option;
    if (option == DIALOGUE_TEMPLE_HEAL) {
        heal();
    } else if (option == DIALOGUE_TEMPLE_DONATE) {
        donate();
    } else if (IsSkillLearningDialogue(option)) {
        learnSelectedSkill(GetLearningDialogueSkill(option));
    }
}

void GUIWindow_Temple::houseSpecificDialogue() {
    // TODO(pskelton): check this behaviour
    if (!pParty->hasActiveCharacter()) {  // avoid nzi
        pParty->setActiveToFirstCanAct();
        updateTopics();
    }

    switch (_currentDialogue) {
      case DIALOGUE_MAIN:
        mainDialogue();
        break;
      case DIALOGUE_LEARN_SKILLS:
        learnSkillsDialogue(colorTable.PaleCanary);
        break;
      default:
        defer([this] { goBack(); }, DEFERRED_CALL_INPUT);
        break;
    }
}

std::vector<DialogueId> GUIWindow_Temple::listDialogueOptions() {
    switch (_currentDialogue) {
      case DIALOGUE_MAIN:
        return {DIALOGUE_TEMPLE_HEAL, DIALOGUE_TEMPLE_DONATE, DIALOGUE_LEARN_SKILLS};
      case DIALOGUE_LEARN_SKILLS:
        return {DIALOGUE_LEARN_UNARMED, DIALOGUE_LEARN_DODGE, DIALOGUE_LEARN_MERCHANT};
      default:
        return {};
    }
}

void GUIWindow_Temple::updateDialogueOnEscape() {
    if (IsSkillLearningDialogue(_currentDialogue)) {
        _currentDialogue = DIALOGUE_LEARN_SKILLS;
        return;
    }
    if (_currentDialogue == DIALOGUE_MAIN) {
        _currentDialogue = DIALOGUE_NULL;
        return;
    }
    _currentDialogue = DIALOGUE_MAIN;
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
