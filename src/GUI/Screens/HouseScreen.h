#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Engine/Data/HouseEnums.h"
#include "Engine/Tables/HouseTable.h"

#include "GUI/GUIDialogues.h"
#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Widgets/DialogueTextWidget.h"
#include "GUI/Widgets/HouseMovieWidget.h"
#include "GUI/Widgets/HousePageWidget.h"
#include "GUI/Widgets/HouseSpeakersWidget.h"
#include "GUI/Widgets/RightColumnWidget.h"
#include "GUI/Widgets/TopicListWidget.h"
#include "GUI/Widgets/YesNoWidget.h"

#include "Utility/IndexedArray.h"

#include "Library/Geometry/Size.h"
#include "Library/Signals/Signal.h"

#include "InGameScreen.h"

struct NPCData;

enum class HouseSoundType : uint32_t {
    HOUSE_SOUND_GENERAL_GREETING = 1,
    HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD = 2,

    HOUSE_SOUND_MAGIC_GUILD_MEMBERS_ONLY = 3,
    HOUSE_SOUND_SHOP_GOODBYE_RUDE = 3,
    HOUSE_SOUND_SHOP_GOODBYE_POLITE = 4,
    HOUSE_SOUND_ALCHEMY_SHOP_GOODBYE_REGULAR = 3,
    HOUSE_SOUND_ALCHEMY_SHOP_GOODBYE_BOUGHT = 4,
    HOUSE_SOUND_TEMPLE_GOODBYE = 3,
    HOUSE_SOUND_BANK_GOODBYE = 3,
    HOUSE_SOUND_TAVERN_RENT_ROOM = 2,
    HOUSE_SOUND_TAVERN_BUY_FOOD = 3,
    HOUSE_SOUND_TAVERN_NOT_ENOUGH_GOLD = 4,
    HOUSE_SOUND_TRAINING_TRAIN = 2,
    HOUSE_SOUND_TRAINING_CANT_TRAIN = 3,
    HOUSE_SOUND_TRAINING_NOT_ENOUGH_GOLD = 4,
    HOUSE_SOUND_TRANSPORT_TRAVEL = 2,
    HOUSE_SOUND_TRANSPORT_NOT_ENOUGH_GOLD = 3
};
using enum HouseSoundType;

void BackToHouseMenu();

/**
 * @offset 0x44606A
 */
void prepareHouse(HouseId house);

void createHouseUI(HouseId houseId);

/**
 * @offset 0x44622E
 */
bool enterHouse(HouseId uHouseID);

/**
 * @offset 0x4B1E92
 */
void playHouseSound(HouseId houseID, HouseSoundType type);

/**
 * @param houseId                       House whose sound to look up.
 * @param type                          Which of the house's sounds.
 * @return                              How long the sound plays. Zero if the house has no sounds.
 */
int64_t houseSoundLengthMs(HouseId houseId, HouseSoundType type);

/**
 * What a topic of the proprietor's did when the player picked it, see `HouseScreen::houseDialogueOptionSelected()`.
 */
enum class TopicResult {
    TOPIC_OPENED, // Opened its page, or a screen in place of the house, as renting a room does.
    TOPIC_ACTED,  // Acted and left the current page open.
};
using enum TopicResult;

/**
 * Inside a house: the house's movie in the middle of the 3D view, with what the speaker says at its bottom. The right
 * column has a stack of pages. The first one shows the people to talk to. Picking one opens a page with their topics,
 * and a topic can open a page of its own. Escape and the exit button close the page on top, and on the first page they
 * leave the house. In a house with one person their topics are the page to leave from.
 */
class HouseScreen : public InGameScreen {
 public:
    /**
     * Creates the screen without pages, see `openFirstPage()`.
     *
     * @param houseId                   The house, whose people are in `houseNpcs`.
     */
    explicit HouseScreen(HouseId houseId);
    virtual ~HouseScreen() override;

    virtual void close() override;

    virtual void updateWidgets() override;

    virtual void escape() override;

    /**
     * Opens the page with the people to talk to, and if there's one, talks to them.
     */
    void openFirstPage();

    /**
     * Goes back a page, or leaves the house where there's none to go back to.
     */
    void goBack();

    /**
     * Goes back to the page with the people to talk to, without leaving the house.
     */
    void goBackToFirstPage();

    HouseType buildingType() const {
        return houseTable[houseId()].uType;
    }

    HouseId houseId() const {
        return _houseId;
    }

    /**
     * @return                          Topic whose page is open, see `HousePageWidget`.
     */
    DialogueId currentDialogue() const {
        return _pages.empty() ? DIALOGUE_NULL : _pages.back()->dialogue();
    }

    /**
     * @return                          Whether the player is typing an amount of gold, see `addAmount()`.
     */
    [[nodiscard]] bool isAskingAmount() const {
        return !_pages.empty() && _pages.back()->amount();
    }

 protected:
    /**
     * Adds to a new page what the house has on it. The base class has the people to talk to for the first page.
     *
     * @param page                      Page of the proprietor's or the first one. It's already on the screen.
     */
    virtual void buildPage(HousePageWidget *page);

    /**
     * @param page                      Page of the proprietor's.
     * @return                          What the page shows in place of its content, or none if it shows the content.
     *                                  The base class has the reasons why the house does nothing for the active
     *                                  character.
     */
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const;

    /**
     * @param topic                     Topic on a page of the proprietor's that has no notice.
     * @return                          Text of the topic, or none when the proprietor doesn't offer it to the active
     *                                  character. A skill is offered to a character who can learn it.
     */
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const;

    /**
     * Opens the page of a proprietor's topic, or acts right away if the topic has no page. The base class does the
     * latter for a skill, which the active character learns.
     *
     * @param topic                     The topic that the player picked.
     * @return                          What the topic did.
     */
    virtual TopicResult houseDialogueOptionSelected(DialogueId topic);

    /**
     * @return                          Whether the first character who can act becomes active for the proprietor when
     *                                  there's no active one.
     */
    [[nodiscard]] virtual bool picksActiveCharacter() const {
        return false;
    }

    /**
     * @return                          Whether the party can close a page now.
     */
    [[nodiscard]] virtual bool canGoBack() const {
        return true;
    }

    /**
     * @return                          What is said on the page on top, or an empty text. The base class has what an
     *                                  NPC says.
     */
    [[nodiscard]] virtual std::string spokenText() const;

    /**
     * @param amount                    Amount of gold that the player typed, see `addAmount()`.
     */
    virtual void amountEntered(int amount) {}

    virtual void playHouseGoodbyeSpeech() {}

    /**
     * Opens a page over the others.
     *
     * @param dialogue                  Topic of the page.
     * @param npcTopics                 Topics of an NPC's page that isn't their main one.
     */
    void openPage(DialogueId dialogue, const std::vector<DialogueId> &npcTopics = {});

    /**
     * @param page                      Page to add topics to.
     * @param topics                    The topics.
     * @param currentColor              Color of the current one.
     * @param spacing                   How they are stacked.
     */
    void addTopics(HousePageWidget *page, const std::vector<DialogueId> &topics, Color currentColor,
                   TopicSpacing spacing = TOPICS_SPREAD);

    /**
     * @param page                      Page to add skills to learn to, with what learning one costs above them.
     * @param skills                    Topics of the skills.
     * @param currentColor              Color of the current one.
     */
    void addSkills(HousePageWidget *page, const std::vector<DialogueId> &skills, Color currentColor);

    /**
     * @param page                      Page to add a field to in which the player types an amount of gold. Enter gives
     *                                  it to `amountEntered()` and goes back, and so does losing the focus, without the
     *                                  amount.
     */
    void addAmount(HousePageWidget *page);

    /**
     * @param page                      Page of the proprietor's.
     * @return                          Whether the proprietor offers the active character one of the topics on it.
     */
    [[nodiscard]] bool offersTopics(const HousePageWidget &page) const;

    /**
     * @return                          Notice that the proprietor has no skill to teach the active character.
     */
    [[nodiscard]] HouseNotice nothingToLearnNotice() const;

    /**
     * @return                          Line with what learning a skill costs the active character.
     */
    [[nodiscard]] std::string skillCostText() const;

    /**
     * @return                          Whether there's an active character who can act.
     */
    [[nodiscard]] static bool canCharacterAct();

    /**
     * @return                          Panel in the 3D view, 460 by 344 art pixels unless `setCoveringScene()` changes
     *                                  it, under what the speaker says, for what a house shows there.
     */
    [[nodiscard]] CanvasWidget *scene() {
        return &_scene;
    }

    /**
     * @return                          Emitted for a click on the 3D view that doesn't answer whether to go through a
     *                                  way into another map.
     */
    [[nodiscard]] SignalView<> &viewClicked() {
        return _viewClicked;
    }

    /**
     * @param size                      Size of `scene()` and `view()` for a scene that covers the house's picture. The
     *                                  picture, what the speaker says and the click area of the 3D view hide under it.
     *                                  Empty gives them back, at `VIEW_OPENING_SIZE`.
     */
    void setCoveringScene(std::optional<Sizei> size);

 protected:
    HouseId _houseId = HOUSE_INVALID;
    bool _transactionPerformed = false;

 private:
    /**
     * Opens the page of somebody in the house, their topics or, for a way into another map, the question whether to go.
     *
     * @param speaker                   Index in `houseNpcs`.
     * @offset 0x4B4224
     */
    void pickSpeaker(int speaker);

    /**
     * Opens a page with topics that an NPC's topic leads to, in place of the last such page.
     *
     * @param topics                    The topics.
     */
    void openNpcTopics(const std::vector<DialogueId> &topics);

    /**
     * Puts away the item in the hand and closes the page on top, unless the party can't go back.
     *
     * @return                          Whether the party stays in the house.
     */
    bool goBackOnePage();

    void closePage();

    /**
     * Fits the controls beside the pages to the page on top.
     */
    void pageChanged();

    /**
     * Does what a click on a topic of the page on top does, if whoever the party talks to still offers it.
     *
     * @param topic                     The topic.
     */
    void selectTopic(DialogueId topic);

    /**
     * @param topic                     Topic of the proprietor's that the party picked.
     *
     * @offset 0x4BCACC
     */
    void selectProprietorTopic(DialogueId topic);

    /**
     * @param topic                     Topic of the NPC whom the party talks to.
     * @return                          Whether that ends the conversation.
     */
    [[nodiscard]] bool selectNpcTopic(DialogueId topic);

    /**
     * Offers to hire the NPC whom the party talks to.
     *
     * TODO(Nik-RE-dev): untested until houses NPC can join the party
     *
     * @offset 0x4B40E6
     */
    void openHiringTopics();

    /**
     * Goes through the way into another map that the party picked.
     */
    void confirmTransition();

    /**
     * Teaches the active character a skill for gold, if the character's class can learn it and the party can pay.
     *
     * @param skill                     Skill to learn.
     */
    void learnSelectedSkill(Skill skill);

    /**
     * @return                          Notice of the page on top, see `proprietorNotice()`.
     */
    [[nodiscard]] std::optional<HouseNotice> notice() const;

    /**
     * @param topic                     Topic of the page on top, when it has no notice.
     * @return                          Text of the topic, or none when whoever the party talks to doesn't offer it now.
     */
    [[nodiscard]] std::optional<std::string> topicText(DialogueId topic) const;

    void pickActiveCharacter();

 private:
    StackWidget *_pageStack = nullptr; // On the column's tablet.
    std::vector<std::unique_ptr<HousePageWidget>> _pages; // On `_pageStack`, the one on top last.
    HouseSpeakersWidget _speakers; // On the first page.
    GuiTimer _frameTimer{page()}; // Runs where the proprietor needs an active character, see `picksActiveCharacter()`.
    RightColumnWidget _column;
    Button _exit;
    YesNoWidget _answers{"HouseTransition"}; // In place of the exit button while a way into another map is picked.
    Button _viewButton; // The 3D view, which a page can take clicks on.
    Signal<> _viewClicked;
    HouseMovieWidget _movie;
    CanvasWidget _scene;
    DialogueTextWidget _dialogueText;
};

// Originally was a packed struct.
struct HouseAnimDescr {
    std::string video_name;
    int field_4 = 0;
    int house_npc_id = 0;
    HouseType uBuildingType = HOUSE_TYPE_INVALID; // Originally was 1 byte.
    uint8_t uRoomSoundId = 0;
    uint16_t padding_e = 0;
};

extern std::array<const HouseAnimDescr, 196> pAnimatedRooms;

extern const IndexedArray<int, HOUSE_TYPE_WEAPON_SHOP, HOUSE_TYPE_DARK_GUILD> itemAmountInShop;

extern std::vector<HouseNpcDesc> houseNpcs;
// TODO(captainurist): move into HouseScreen. Which NPC the party talks to is the house's state.
extern int currentHouseNpc;
