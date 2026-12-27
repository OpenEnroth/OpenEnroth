#include "MagicGuildScreen.h"

#include <algorithm>
#include <cassert>
#include <optional>
#include <string>
#include <vector>

#include "Engine/Data/HouseEnumFunctions.h"
#include "Engine/GUIDialogues.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Item.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/MerchantTable.h"

#include "GUI/Widgets/SpellPopup.h"

#include "Library/Color/ColorTable.h"

static constexpr IndexedArray<MagicSchool, HOUSE_TYPE_FIRE_GUILD, HOUSE_TYPE_DARK_GUILD> guildSpellsSchool = {
    {HOUSE_TYPE_FIRE_GUILD,   MAGIC_SCHOOL_FIRE},
    {HOUSE_TYPE_AIR_GUILD,    MAGIC_SCHOOL_AIR},
    {HOUSE_TYPE_WATER_GUILD,  MAGIC_SCHOOL_WATER},
    {HOUSE_TYPE_EARTH_GUILD,  MAGIC_SCHOOL_EARTH},
    {HOUSE_TYPE_SPIRIT_GUILD, MAGIC_SCHOOL_SPIRIT},
    {HOUSE_TYPE_MIND_GUILD,   MAGIC_SCHOOL_MIND},
    {HOUSE_TYPE_BODY_GUILD,   MAGIC_SCHOOL_BODY},
    {HOUSE_TYPE_LIGHT_GUILD,  MAGIC_SCHOOL_LIGHT},
    {HOUSE_TYPE_DARK_GUILD,   MAGIC_SCHOOL_DARK}
};

static constexpr IndexedArray<DialogueId, HOUSE_TYPE_FIRE_GUILD, HOUSE_TYPE_DARK_GUILD> learnableMagicSkillDialogue = {
    {HOUSE_TYPE_FIRE_GUILD,   DIALOGUE_LEARN_FIRE},
    {HOUSE_TYPE_AIR_GUILD,    DIALOGUE_LEARN_AIR},
    {HOUSE_TYPE_WATER_GUILD,  DIALOGUE_LEARN_WATER},
    {HOUSE_TYPE_EARTH_GUILD,  DIALOGUE_LEARN_EARTH},
    {HOUSE_TYPE_SPIRIT_GUILD, DIALOGUE_LEARN_SPIRIT},
    {HOUSE_TYPE_MIND_GUILD,   DIALOGUE_LEARN_MIND},
    {HOUSE_TYPE_BODY_GUILD,   DIALOGUE_LEARN_BODY},
    {HOUSE_TYPE_LIGHT_GUILD,  DIALOGUE_LEARN_LIGHT},
    {HOUSE_TYPE_DARK_GUILD,   DIALOGUE_LEARN_DARK}
};

static constexpr IndexedArray<DialogueId, HOUSE_TYPE_FIRE_GUILD, HOUSE_TYPE_DARK_GUILD> learnableAdditionalSkillDialogue = {
    {HOUSE_TYPE_FIRE_GUILD,   DIALOGUE_LEARN_LEARNING},
    {HOUSE_TYPE_AIR_GUILD,    DIALOGUE_LEARN_LEARNING},
    {HOUSE_TYPE_WATER_GUILD,  DIALOGUE_LEARN_LEARNING},
    {HOUSE_TYPE_EARTH_GUILD,  DIALOGUE_LEARN_LEARNING},
    {HOUSE_TYPE_SPIRIT_GUILD, DIALOGUE_LEARN_MEDITATION},
    {HOUSE_TYPE_MIND_GUILD,   DIALOGUE_LEARN_MEDITATION},
    {HOUSE_TYPE_BODY_GUILD,   DIALOGUE_LEARN_MEDITATION},
    {HOUSE_TYPE_LIGHT_GUILD,  DIALOGUE_NULL},
    {HOUSE_TYPE_DARK_GUILD,   DIALOGUE_NULL}
};

static constexpr IndexedArray<Mastery, HOUSE_FIRST_MAGIC_GUILD, HOUSE_LAST_MAGIC_GUILD> guildSpellsMastery = {
    {HOUSE_FIRE_GUILD_EMERALD_ISLAND,   MASTERY_NOVICE},
    {HOUSE_FIRE_GUILD_HARMONDALE,       MASTERY_EXPERT},
    {HOUSE_FIRE_GUILD_TULAREAN_FOREST,  MASTERY_MASTER},
    {HOUSE_FIRE_GUILD_MOUNT_NIGHON,     MASTERY_GRANDMASTER},
    {HOUSE_AIR_GUILD_EMERALD_ISLAND,    MASTERY_NOVICE},
    {HOUSE_AIR_GUILD_HARMONDALE,        MASTERY_EXPERT},
    {HOUSE_AIR_GUILD_TULAREAN_FOREST,   MASTERY_MASTER},
    {HOUSE_AIR_GUILD_CELESTE,           MASTERY_GRANDMASTER},
    {HOUSE_WATER_GUILD_HARMONDALE,      MASTERY_NOVICE},
    {HOUSE_WATER_GUILD_TULAREAN_FOREST, MASTERY_EXPERT},
    {HOUSE_WATER_GUILD_BRACADA_DESERT,  MASTERY_MASTER},
    {HOUSE_WATER_GUILD_EVENMORN_ISLAND, MASTERY_GRANDMASTER},
    {HOUSE_EARTH_GUILD_HARMONDALE,      MASTERY_NOVICE},
    {HOUSE_EARTH_GUILD_TULAREAN_FOREST, MASTERY_EXPERT},
    {HOUSE_EARTH_GUILD_STONE_CITY,      MASTERY_MASTER},
    {HOUSE_EARTH_GUILD_PIT,             MASTERY_GRANDMASTER},
    {HOUSE_SPIRIT_GUILD_EMERALD_ISLAND, MASTERY_NOVICE},
    {HOUSE_SPIRIT_GUILD_HARMONDALE,     MASTERY_EXPERT},
    {HOUSE_SPIRIT_GUILD_DEYJA,          MASTERY_MASTER},
    {HOUSE_SPIRIT_GUILD_ERATHIA,        MASTERY_GRANDMASTER},
    {HOUSE_MIND_GUILD_HARMONDALE,       MASTERY_NOVICE},
    {HOUSE_MIND_GUILD_ERATHIA,          MASTERY_EXPERT},
    {HOUSE_MIND_GUILD_TATALIA,          MASTERY_MASTER},
    {HOUSE_MIND_GUILD_AVLEE,            MASTERY_GRANDMASTER},
    {HOUSE_BODY_GUILD_EMERALD_ISLAND,   MASTERY_NOVICE},
    {HOUSE_BODY_GUILD_HARMONDALE,       MASTERY_EXPERT},
    {HOUSE_BODY_GUILD_ERATHIA,          MASTERY_MASTER},
    {HOUSE_BODY_GUILD_AVLEE,            MASTERY_GRANDMASTER},
    {HOUSE_LIGHT_GUILD_BRACADA_DESERT,  MASTERY_EXPERT},
    {HOUSE_LIGHT_GUILD_CELESTE,         MASTERY_GRANDMASTER},
    {HOUSE_DARK_GUILD_DEYJA,            MASTERY_EXPERT},
    {HOUSE_DARK_GUILD_PIT,              MASTERY_GRANDMASTER}
};

MagicGuildScreen::MagicGuildScreen(HouseId houseId) : WaresScreen(houseId) {}

MagicGuildScreen::~MagicGuildScreen() = default;

std::optional<std::string> MagicGuildScreen::statusPrompt() const {
    if (!isWaresTopic(currentDialogue()) || !canCharacterAct())
        return std::nullopt;
    return std::string(localization->str(LSTR_SELECT_THE_ITEM_TO_BUY));
}

void MagicGuildScreen::buildPage(HousePageWidget *page) {
    if (page->dialogue() != DIALOGUE_MAIN) {
        WaresScreen::buildPage(page);
        return;
    }

    std::vector<DialogueId> skills = {learnableMagicSkillDialogue[buildingType()]};
    if (DialogueId skill = learnableAdditionalSkillDialogue[buildingType()]; skill != DIALOGUE_NULL)
        skills.push_back(skill);
    page->addText([this, skills] {
        bool hasSkills = std::ranges::any_of(skills, [this](DialogueId skill) { return proprietorTopicText(skill).has_value(); });
        return hasSkills ? skillCostText() : std::string();
    }, colorTable.White);

    std::vector<DialogueId> topics = {DIALOGUE_GUILD_BUY_BOOKS};
    topics.insert(topics.end(), skills.begin(), skills.end());
    addTopics(page, topics, colorTable.PaleCanary);
}

std::optional<HouseNotice> MagicGuildScreen::proprietorNotice(const HousePageWidget &page) const {
    if (page.dialogue() == DIALOGUE_MAIN && pParty->hasActiveCharacter() && !isMember())
        return HouseNotice(pNPCTopics[121].pText, colorTable.PaleCanary); // You must be a member.
    return WaresScreen::proprietorNotice(page);
}

std::optional<std::string> MagicGuildScreen::proprietorTopicText(DialogueId topic) const {
    if (topic == DIALOGUE_GUILD_BUY_BOOKS)
        return localization->str(LSTR_BUY_SPELLS);
    return WaresScreen::proprietorTopicText(topic);
}

bool MagicGuildScreen::isWaresTopic(DialogueId topic) const {
    return topic == DIALOGUE_GUILD_BUY_BOOKS;
}

Item *MagicGuildScreen::ware(int slot) const {
    return &pParty->spellBooksInGuilds[houseId()][slot];
}

Pointi MagicGuildScreen::shelfPosition(int slot, Sizei) const {
    return {32 + 70 * (slot % 6), slot < 6 ? 90 : 250}; // Two rows of six books.
}

std::optional<PopupSubject> MagicGuildScreen::warePopup(Item *item) const {
    return spellSubject(spellForSpellbook(item->itemId), MASTERY_NOVICE);
}

std::string MagicGuildScreen::warePhrase(Item *item) const {
    return pMerchantsBuyPhrases[pParty->activeCharacter().SelectPhrasesTransaction(item, HOUSE_TYPE_MAGIC_SHOP, houseId(), SHOP_ACTION_BUY)];
}

Time &MagicGuildScreen::restockTime() const {
    return pParty->PartyTimes.guildNextRefreshTime[houseId()];
}

void MagicGuildScreen::restock() {
    HouseType guildType = buildingType();

    // Combined guilds exist only in MM6/MM8 and need to be processed separately
    assert(guildType >= HOUSE_TYPE_FIRE_GUILD && guildType <= HOUSE_TYPE_DARK_GUILD);

    MagicSchool schoolType = guildSpellsSchool[guildType];
    Mastery maxMastery = guildSpellsMastery[houseId()];
    Segment<ItemId> spellbooksForGuild = spellbooksForSchool(schoolType, maxMastery);

    for (int i = 0; i < itemAmountInShop[guildType]; ++i) {
        ItemId pItemNum = grng->randomSample(spellbooksForGuild);

        if (pItemNum == ITEM_SPELLBOOK_DIVINE_INTERVENTION && !pParty->_questBits[QBIT_DIVINE_INTERVENTION_RETRIEVED])
            pItemNum = ITEM_SPELLBOOK_SUNRAY;

        Item *itemSpellbook = &pParty->spellBooksInGuilds[houseId()][i];
        itemSpellbook->Reset();
        itemSpellbook->itemId = pItemNum;
        itemSpellbook->SetIdentified();
    }
}

bool MagicGuildScreen::isMember() const {
    return pParty->activeCharacter()._achievedAwardsBits[membershipAwardForGuild(houseId())];
}
