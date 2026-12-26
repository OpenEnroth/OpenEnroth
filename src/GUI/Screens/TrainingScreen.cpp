#include "TrainingScreen.h"

#include <optional>
#include <string>
#include <vector>
#include <limits>

#include "Engine/Engine.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"

#include "GUI/Widgets/StatusBar.h"

#include "Library/Color/ColorTable.h"

static constexpr IndexedArray<int, HOUSE_FIRST_TRAINING_HALL, HOUSE_LAST_TRAINING_HALL> trainingHallMaxLevels = {
    {HOUSE_TRAINING_HALL_EMERALD_ISLAND, 5},
    {HOUSE_TRAINING_HALL_HARMONDALE, 15},
    {HOUSE_TRAINING_HALL_ERATHIA, 25},
    {HOUSE_TRAINING_HALL_TULAREAN_FOREST, 25},
    {HOUSE_TRAINING_HALL_CELESTE, 200},
    {HOUSE_TRAINING_HALL_PIT, 200},
    {HOUSE_TRAINING_HALL_MOUNT_NIGHON, std::numeric_limits<int>::max()}, // no limit
    {HOUSE_TRAINING_HALL_TATALIA, 50},
    {HOUSE_TRAINING_HALL_AVLEE, 50},
    {HOUSE_TRAINING_HALL_STONE_CITY, 100},
};

std::optional<std::string> TrainingScreen::proprietorTopicText(DialogueId topic) const {
    if (topic != DIALOGUE_TRAINING_HALL_TRAIN)
        return HouseScreen::proprietorTopicText(topic);

    const Character &character = pParty->activeCharacter();
    int pPrice = PriceCalculator::trainingCostForPlayer(&character, houseTable[houseId()]);
    uint64_t expForNextLevel = 1000ull * character.uLevel * (character.uLevel + 1) / 2;
    if (character.uLevel >= trainingHallMaxLevels[houseId()])
        return fmt::format("{}\n \n{}", localization->str(LSTR_WITH_YOUR_SKILLS_YOU_SHOULD_BE_WORKING), localization->str(LSTR_SORRY_BUT_WE_ARE_UNABLE_TO_TRAIN_YOU));
    if (character.experience < expForNextLevel)
        return localization->format(LSTR_YOU_NEED_D_MORE_EXPERIENCE_TO_TRAIN_TO, expForNextLevel - character.experience, character.uLevel + 1);
    return localization->format(LSTR_TRAIN_TO_LEVEL_D_FOR_D_GOLD, character.uLevel + 1, pPrice);
}

void TrainingScreen::train() {
    int pPrice = PriceCalculator::trainingCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()]);
    uint64_t expForNextLevel = 1000ull * pParty->activeCharacter().uLevel * (pParty->activeCharacter().uLevel + 1) / 2;

    if (pParty->activeCharacter().uLevel < trainingHallMaxLevels[houseId()]) {
        if (pParty->activeCharacter().experience >= expForNextLevel) {
            if (pParty->GetGold() >= pPrice) {
                pParty->TakeGold(pPrice);
                playHouseSound(houseId(), HOUSE_SOUND_TRAINING_TRAIN);
                pParty->activeCharacter().uLevel++;
                pParty->activeCharacter().uSkillPoints += pParty->activeCharacter().uLevel / 10 + 5;
                pParty->activeCharacter().health = pParty->activeCharacter().GetMaxHealth();
                pParty->activeCharacter().mana = pParty->activeCharacter().GetMaxMana();
                int maxLevelStepsBefore = *std::max_element(_charactersTrainedLevels.begin(), _charactersTrainedLevels.end());
                _charactersTrainedLevels[pParty->activeCharacterIndex()]++;
                int maxLevelStepsAfter = *std::max_element(_charactersTrainedLevels.begin(), _charactersTrainedLevels.end());
                if (maxLevelStepsAfter > maxLevelStepsBefore) {
                    Duration trainingTime = timeUntilDawn() + Duration::fromHours(4);
                    if (houseId() == HOUSE_TRAINING_HALL_PIT || houseId() == HOUSE_TRAINING_HALL_MOUNT_NIGHON)
                        trainingTime += Duration::fromHours(12);
                    restAndHeal(trainingTime + Duration::fromDays(7));
                    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)
                        pOutdoor->SetFog();
                }
                pParty->activeCharacter().playReaction(SPEECH_LEVEL_UP);

                engine->_statusBar->setEvent(LSTR_S_IS_NOW_LEVEL_LU_AND_HAS_EARNED_LU, pParty->activeCharacter().name,
                                    pParty->activeCharacter().uLevel, pParty->activeCharacter().uLevel / 10 + 5);
                return;
            }

            engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
            playHouseSound(houseId(), HOUSE_SOUND_TRAINING_NOT_ENOUGH_GOLD);
            return;
        }
    }

    playHouseSound(houseId(), HOUSE_SOUND_TRAINING_CANT_TRAIN);
}

TrainingScreen::TrainingScreen(HouseId houseId) : HouseScreen(houseId) {
    _charactersTrainedLevels.resize(pParty->pCharacters.size());
    std::fill(_charactersTrainedLevels.begin(), _charactersTrainedLevels.end(), 0);
    keepCharacterActive();
}

TopicResult TrainingScreen::houseDialogueOptionSelected(DialogueId topic) {
    if (topic != DIALOGUE_TRAINING_HALL_TRAIN)
        return HouseScreen::houseDialogueOptionSelected(topic);
    train();
    return TOPIC_ACTED;
}

void TrainingScreen::buildPage(HousePageWidget *page) {
    if (page->dialogue() == DIALOGUE_MAIN) {
        addTopics(page, {DIALOGUE_TRAINING_HALL_TRAIN, DIALOGUE_LEARN_SKILLS}, colorTable.Sunflower);
    } else if (page->dialogue() == DIALOGUE_LEARN_SKILLS) {
        addSkills(page, {DIALOGUE_LEARN_ARMSMASTER, DIALOGUE_LEARN_BODYBUILDING}, colorTable.Sunflower);
    } else {
        HouseScreen::buildPage(page);
    }
}
