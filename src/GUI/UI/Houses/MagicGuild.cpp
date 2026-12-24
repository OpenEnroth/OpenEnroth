#include "MagicGuild.h"

#include <optional>
#include <string>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Item.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/MerchantTable.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/AssetsManager.h"
#include "Engine/Data/HouseEnumFunctions.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/Houses/Shops.h"
#include "GUI/UI/Popups/SpellPopup.h"

#include "Media/Audio/AudioPlayer.h"

#include "Io/Mouse.h"

#include "Engine/Random/Random.h"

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

GUIWindow_MagicGuild::GUIWindow_MagicGuild(HouseId houseId) : GUIWindow_House(houseId), _shelves(_shopBackground) {
    _shelves.setVisible(false);
    scene()->addChild(&_shelves, {0, 0});
}

GUIWindow_MagicGuild::~GUIWindow_MagicGuild() = default;

TopicResult GUIWindow_MagicGuild::houseDialogueOptionSelected(DialogueId option) {
    if (option == DIALOGUE_GUILD_BUY_BOOKS) {
        if (pParty->PartyTimes.guildNextRefreshTime[houseId()] >= pParty->GetPlayingTime()) {
            for (int i = 0; i < itemAmountInShop[buildingType()]; ++i)
                if (pParty->spellBooksInGuilds[houseId()][i].itemId != ITEM_NULL)
                    shop_ui_items_in_store[i] = assets->getIcon(pParty->spellBooksInGuilds[houseId()][i].GetIconName());
        } else {
            Time nextGenTime = pParty->GetPlayingTime() + Duration::fromDays(houseTable[houseId()].generation_interval_days);
            generateSpellBooksForGuild();
            pParty->PartyTimes.guildNextRefreshTime[houseId()] = nextGenTime;
        }
    }
    return GUIWindow_House::houseDialogueOptionSelected(option);
}

void GUIWindow_MagicGuild::buildPage(HousePage *page) {
    if (page->dialogue() != DIALOGUE_MAIN) {
        GUIWindow_House::buildPage(page);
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

void GUIWindow_MagicGuild::houseScreenClick() {
    if (!canCharacterAct()) {
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }

    int slot = _shelves.itemAt(mouse->position());
    if (slot < 0)
        return;

    Item &boughtItem = pParty->spellBooksInGuilds[houseId()][slot];
    if (boughtItem.itemId == ITEM_NULL)
        return; // Bought since the last frame.

    float fPriceMultiplier = houseTable[houseId()].fPriceMultiplier;
    int uPriceItemService = PriceCalculator::itemBuyingPriceForPlayer(&pParty->activeCharacter(), boughtItem.GetValue(), fPriceMultiplier);

    if (pParty->GetGold() < uPriceItemService) {
        playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
        return;
    }

    std::optional<Pointi> pos = pParty->activeCharacter().inventory.findSpace(boughtItem);
    if (pos) {
        boughtItem.SetIdentified();
        pParty->activeCharacter().inventory.add(*pos, boughtItem);
        _transactionPerformed = true;
        pParty->TakeGold(uPriceItemService);
        boughtItem.Reset();
        pParty->activeCharacter().playReaction(SPEECH_ITEM_BUY);
        return;
    }

    pParty->activeCharacter().playReaction(SPEECH_NO_ROOM);
    engine->_statusBar->setEvent(LSTR_PACK_IS_FULL);
}

std::optional<PopupSubject> GUIWindow_MagicGuild::popupSubjectAt(Pointi point) {
    int slot = _shelves.itemAt(point);
    if (slot < 0 || pParty->spellBooksInGuilds[houseId()][slot].itemId == ITEM_NULL)
        return std::nullopt;
    return spellSubject(spellForSpellbook(pParty->spellBooksInGuilds[houseId()][slot].itemId), MASTERY_NOVICE);
}

std::optional<HouseNotice> GUIWindow_MagicGuild::proprietorNotice(const HousePage &page) const {
    if (page.dialogue() == DIALOGUE_MAIN && pParty->hasActiveCharacter() && !isMember())
        return HouseNotice(pNPCTopics[121].pText, colorTable.PaleCanary); // You must be a member.
    if (std::optional<HouseNotice> result = GUIWindow_House::proprietorNotice(page))
        return result;
    return page.dialogue() == DIALOGUE_GUILD_BUY_BOOKS ? booksNotice() : std::nullopt;
}

std::optional<std::string> GUIWindow_MagicGuild::proprietorTopicText(DialogueId topic) const {
    if (topic == DIALOGUE_GUILD_BUY_BOOKS)
        return localization->str(LSTR_BUY_SPELLS);
    return GUIWindow_House::proprietorTopicText(topic);
}

void GUIWindow_MagicGuild::generateSpellBooksForGuild() {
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

        shop_ui_items_in_store[i] = assets->getIcon(pItemTable->items[pItemNum].iconName);
    }
}

void GUIWindow_MagicGuild::updateWidgets() {
    _shelves.setVisible(currentDialogue() == DIALOGUE_GUILD_BUY_BOOKS);
    if (_shelves.isVisible()) {
        for (int slot = 0; slot < itemAmountInShop[buildingType()]; slot++) { // Two rows of six books.
            bool isSold = pParty->spellBooksInGuilds[houseId()][slot].itemId == ITEM_NULL;
            _shelves.setItem(slot, isSold ? nullptr : shop_ui_items_in_store[slot], {32 + 70 * (slot % 6), slot < 6 ? 90 : 250});
        }
    }
    GUIWindow_House::updateWidgets();
}

std::optional<std::string> GUIWindow_MagicGuild::statusPrompt() const {
    if (currentDialogue() != DIALOGUE_GUILD_BUY_BOOKS || !canCharacterAct())
        return std::nullopt;
    return std::string(localization->str(LSTR_SELECT_THE_ITEM_TO_BUY));
}

std::optional<HouseNotice> GUIWindow_MagicGuild::booksNotice() const {
    const auto &books = pParty->spellBooksInGuilds[houseId()];
    if (std::ranges::all_of(books, [](const Item &book) { return book.itemId == ITEM_NULL; })) {
        Duration untilRestock = pParty->PartyTimes.guildNextRefreshTime[houseId()] - pParty->GetPlayingTime();
        return HouseNotice(localization->str(LSTR_PLEASE_TRY_BACK_IN) + MakeDateTimeString(untilRestock), colorTable.PaleCanary);
    }

    int slot = _shelves.itemAt(mouse->position());
    if (slot < 0)
        return std::nullopt;

    Item *item = &pParty->spellBooksInGuilds[houseId()][slot];
    MerchantPhrase phrase = pParty->activeCharacter().SelectPhrasesTransaction(item, HOUSE_TYPE_MAGIC_SHOP, houseId(), SHOP_SCREEN_BUY);
    return HouseNotice(BuildDialogueString(pMerchantsBuyPhrases[phrase], pParty->activeCharacterIndex(), houseNpcs[currentHouseNpc].npc, item, houseId(), SHOP_SCREEN_BUY),
                       colorTable.White);
}

bool GUIWindow_MagicGuild::isMember() const {
    return pParty->activeCharacter()._achievedAwardsBits[membershipAwardForGuild(houseId())];
}
