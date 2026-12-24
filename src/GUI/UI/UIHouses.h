#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/Tables/HouseTable.h"
#include "Engine/MapEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/DialogueOptionList.h"
#include "GUI/UI/DialoguePanel.h"
#include "GUI/UI/HouseMovieView.h"
#include "GUI/UI/NpcPortrait.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/LineEdit.h"
#include "GUI/Widgets/Picture.h"

#include "Utility/IndexedArray.h"

#include "UIHouseEnums.h"

// Right hand side dialogue writing constants
constexpr int SIDE_TEXT_BOX_WIDTH = 144;
constexpr int SIDE_TEXT_BOX_POS_Y = 113;

/**
 * Box in the right column of a house that a message is centered in, where vanilla centers it.
 */
enum class ColumnMessageBox {
    COLUMN_MESSAGE_NOTICE,          // Notices like "Please try back in", and the question of a dungeon entrance.
    COLUMN_MESSAGE_REPLY,           // Under the speaker's name, for what the speaker says about an item or a service.
    COLUMN_MESSAGE_WHOLE_COLUMN,    // All of vanilla's column under the title, in a house that shows nobody.
};
using enum ColumnMessageBox;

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
 * Backs the house dialogue up one level, the way the player's escape does. The level above a house option comes from
 * `GUIWindow_House::updateDialogueOnEscape`. At the speaker's menu the speaker is deselected and the dialogue window
 * closes when the running handler returns.
 *
 * @return                              Whether there is more to back out of. In a house with one NPC, the call
 *                                      that deselects it already returns `false`. With several NPCs it returns
 *                                      `true`, and the next call `false`.
 */
bool houseDialogueGoBack();

/**
 * Backs the house dialogue all the way out, to the house screen with no speaker selected. Doesn't leave the house.
 */
void houseDialogueGoBackToTop();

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
 * Type of NPC you can have dialogue with inside house.
 */
enum class HouseNpcType {
    HOUSE_PROPRIETOR, // default resident in non-simple houses (shop owner, temple priest etc.).
    HOUSE_NPC,        // regular NPC, have description in NPCs table, @npc field is points to it.
    HOUSE_TRANSITION  // transition point to different map, @targetMapID contains ID of target map.
};
using enum HouseNpcType;

struct HouseNpcDesc {
    HouseNpcType type = HOUSE_PROPRIETOR;
    std::string label = "";
    std::shared_ptr<GraphicsImage> icon;
    MapId targetMapID = MAP_INVALID;
    NPCData *npc = nullptr;
};

/**
 * What a topic of the proprietor's did when the player picked it, see `GUIWindow_House::houseDialogueOptionSelected()`.
 */
enum class TopicResult {
    TOPIC_OPENED,   // Opened its page.
    TOPIC_ACTED,    // Acted and left the current page open.
    TOPIC_LEFT,     // Closed the house and opened the screen that takes its place, as renting a room does.
};
using enum TopicResult;

/**
 * Topics of a conversation in a house, over the house's window, which gives them their texts. The house's exit steps
 * the conversation back, and ends it from its main topics.
 */
class GUIWindow_HouseDialogue : public GUIWindow {
 public:
    /**
     * @param house                     House whose column the topics go into.
     */
    explicit GUIWindow_HouseDialogue(GUIWindow_House *house);
    virtual ~GUIWindow_HouseDialogue() override;

    virtual void close() override;

    /**
     * Does the house's Escape, which backs the conversation up a level or leaves the house.
     */
    virtual void escape() override;

    /**
     * Replaces the topics and shows them if there are any, see `setTopicsShown()`.
     *
     * @param topics                    The topics.
     * @param speaker                   Who says them, the proprietor or another NPC, which the ids of the topics'
     *                                  buttons tell apart.
     */
    void setTopics(const std::vector<DialogueId> &topics, HouseNpcType speaker);

    /**
     * @param shown                     Whether the topics are shown. They take input and the conversation's focus then.
     */
    void setTopicsShown(bool shown);

    /**
     * Removes the topics.
     */
    void clearTopics();

    [[nodiscard]] DialogueOptionList *options() {
        return &_options;
    }

 private:
    DialogueOptionList _options;
};

/**
 * Question whether to go through a house into a dungeon, with Yes and No over the four buttons and the dungeon's
 * picture as a button that says yes. The house's window shows the dungeon's name and picture.
 */
class GUIWindow_HouseTransition : public GUIWindow {
 public:
    /**
     * @param house                     House whose column the controls go into.
     * @param hint                      Status bar text over the controls that say yes.
     */
    GUIWindow_HouseTransition(GUIWindow_House *house, std::string_view hint);
    virtual ~GUIWindow_HouseTransition() override;

    virtual void close() override;

    /**
     * Says no, with the house's Escape.
     */
    virtual void escape() override;

 private:
    Button _yes;
    Button _no;
    Button _portrait;
};

/**
 * Inside a house: the house's movie in the middle of the 3D view, with what the speaker says at its bottom. The right
 * column has the house's name, the people to talk to, and once one is picked, the conversation.
 */
class GUIWindow_House : public GameScreenOverlay {
 public:
    using GameScreenOverlay::columnTop; // For the house's conversations, which are in its column.
    using GameScreenOverlay::columnBody;
    using GameScreenOverlay::columnBottom;

    explicit GUIWindow_House(HouseId houseId);
    virtual ~GUIWindow_House() override;

    virtual void close() override;

    virtual void updateWidgets() override;

    /**
     * Goes back, see `goBack()`.
     */
    virtual void escape() override;

    /**
     * Backs the conversation up a level, and from its top, leaves the house.
     */
    void goBack();

    [[nodiscard]] virtual GraphicsImage *viewBackdrop() override {
        return _movie.still();
    }

    HouseType buildingType() const {
        return houseTable[houseId()].uType;
    }

    HouseId houseId() const {
        return _houseId;
    }

    DialogueId currentDialogue() const {
        return _currentDialogue;
    }

    /**
     * @return                          Whether the player is typing an amount of gold, see `askAmount()`.
     */
    [[nodiscard]] bool isAskingAmount() const {
        return _amount.isVisible();
    }

    /**
     * Opens a page of the house. An amount being typed on the page that it takes the place of is dropped.
     *
     * @param dialogue                  Topic whose page to open, `DIALOGUE_MAIN` for the topics, or `DIALOGUE_NULL` when
     *                                  no one is talked to.
     */
    void setCurrentDialogue(DialogueId dialogue);

    /**
     * @return                          The conversation window with topics that the house opened, or null when none
     *                                  is open.
     */
    [[nodiscard]] GUIWindow_HouseDialogue *dialogue() const {
        return _dialogue;
    }

    /**
     * Opens a conversation window without topics in `pDialogueWindow`, or empties the one that is open.
     *
     * @return                          The conversation window.
     */
    GUIWindow_HouseDialogue *openDialogue();

    /**
     * Lets the house know that its conversation window is going away.
     *
     * @param dialogue                  The window being closed.
     */
    void forgetDialogue(GUIWindow_HouseDialogue *dialogue);

    void houseNPCDialogue();
    void initializeProprietorDialogue();
    void initializeNPCDialogue(int npc);
    void initializeNPCDialogueButtons(std::vector<DialogueId> optionList);

    /**
     * Shows that the active character can't do anything in the conversation, for the frame about to be drawn, if that's
     * so.
     *
     * @return                          Whether there's an active character who can act. Without an active character
     *                                  it's false and nothing is shown. With one it's true when no conversation is
     *                                  open.
     */
    bool checkIfPlayerCanInteract();

    /**
     * Lays the topics of the conversation out for the frame about to be drawn.
     *
     * @param currentColor              Color of the current topic, see `DialogueOptionList`.
     * @param topOptionShift            Art pixels the topics start further down. With dense spacing, the y where the
     *                                  first topic starts.
     * @param spacing                   How the topics are stacked.
     */
    void layOutTopics(Color currentColor, int topOptionShift = 0, DialogueOptionSpacing spacing = DIALOGUE_OPTIONS_SPREAD);

    /**
     * Shows the popup of the item under the mouse, while the right button is held, when the house shows items.
     *
     * @offset 0x4B1A2D
     */
    virtual void showItemPopup();

    /**
     * Opens the page of a topic of the proprietor's, by making the topic the current dialogue, or does what a topic
     * that has no page does. Of those the base class has the skills, which the active character learns.
     *
     * @param option                    The topic.
     * @return                          What the topic did.
     */
    virtual TopicResult houseDialogueOptionSelected(DialogueId option);

    virtual void houseSpecificDialogue();
    virtual std::vector<DialogueId> listDialogueOptions();
    virtual void updateDialogueOnEscape();
    virtual void houseScreenClick();
    virtual void playHouseGoodbyeSpeech();

 protected:
    /**
     * @return                          Whether the first character who can act becomes active for the proprietor when
     *                                  there's no active one.
     */
    [[nodiscard]] virtual bool picksActiveCharacter() const {
        return false;
    }

    /**
     * @return                          Whether the proprietor's topics are shown, which takes an active character who
     *                                  can act, unless the house says otherwise.
     */
    [[nodiscard]] virtual bool showsProprietorTopics() const;

    /**
     * @param topic                     Topic of the proprietor's, while `showsProprietorTopics()`.
     * @return                          Text of the topic, or none when the proprietor doesn't offer it to the active
     *                                  character. A skill is offered to a character who can learn it.
     */
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const;

    /**
     * Shows a line of text centered in the right column's text box for the frame about to be drawn.
     *
     * @param y                         Top of the text in vanilla's column, see `GameScreenOverlay::columnBody()`.
     * @param text                      The text, which can wrap.
     * @param color                     Color of the text.
     */
    void showColumnLine(int y, std::string_view text, Color color);

    /**
     * Asks the player to type an amount of gold in the right column. Enter gives it to `amountEntered()`, and then the
     * house goes back, as it does with Escape.
     */
    void askAmount();

    /**
     * @param amount                    Amount of gold that the player typed.
     */
    virtual void amountEntered(int amount) {}

    /**
     * Shows a text centered in a box of the right column for the frame about to be drawn.
     *
     * @param text                      The text.
     * @param color                     Color of the text.
     * @param box                       Box the text is centered in.
     * @param font                      Font of the text, Arrus when null.
     */
    void showColumnMessage(std::string_view text, Color color, ColumnMessageBox box = COLUMN_MESSAGE_NOTICE, GUIFont *font = nullptr);

    /**
     * Shows what the speaker says at the bottom of the 3D view for the frame about to be drawn. An empty text leaves
     * the panel as it is.
     *
     * @param text                      What the speaker says.
     */
    void showSpokenText(std::string_view text);

    /**
     * @return                          Panel in the 3D view, 460 by 344 art pixels unless `setCoveringScene()` changes
     *                                  it, under what the speaker says, for what a house shows there.
     */
    [[nodiscard]] CanvasPanel *scene() {
        return &_scene;
    }

    /**
     * Hides what the house shows in `scene()`, before the frame's dialogue shows what it needs.
     */
    virtual void hideSceneContent() {}

    /**
     * @param size                      Size of `scene()` and `view()` for a scene that covers the house's picture. The
     *                                  picture, what the speaker says and the click area of the 3D view hide under it.
     *                                  Empty gives them back, at `VIEW_OPENING_SIZE`.
     */
    void setCoveringScene(std::optional<Sizei> size);

    void learnSkillsDialogue(Color currentColor);

    HouseId _houseId = HOUSE_INVALID;
    DialogueId _currentDialogue = DIALOGUE_NULL;
    std::shared_ptr<GraphicsImage> _shopBackground; // Only shops and guilds have one.
    bool _transactionPerformed = false;

 private:
    /**
     * @offset 0x4BCACC
     */
    void selectProprietorDialogueOption(DialogueId option);

    /**
     * Teaches the active character a skill for gold, if the character's class can learn it and the party can pay.
     *
     * @param skill                     Skill to learn.
     */
    void learnSelectedSkill(Skill skill);

    /**
     * @param topic                     Topic of the open conversation.
     * @return                          Text of the topic, or none when whoever the party talks to doesn't offer it now.
     */
    [[nodiscard]] std::optional<std::string> topicText(DialogueId topic) const;

    /**
     * Brings the topics of the open conversation up to date with the party: gives each one its text, and hides the
     * ones that whoever the party talks to doesn't offer now. First makes a character active if there's none and the
     * proprietor `picksActiveCharacter()`.
     */
    void updateTopics();

    void hideFrameContent();

    void showNpcHouseNameAndTitle(NPCData *npcData);
    void showNpcHouseGreetingMessage(NPCData *npcData);

 private:
    GUIWindow_HouseDialogue *_dialogue = nullptr; // Owned by `pDialogueWindow`, forgotten when that closes.
    Label _title;
    std::array<NpcPortrait, 6> _portraits;
    std::array<Label, 6> _portraitNames;
    NpcPortrait _speaker;
    Label _speakerName;
    std::array<Label, 3> _lines;
    int _shownLines = 0;
    LineEdit _amount; // Shown while the house asks for an amount.
    Label _message;
    Button _exit;
    Button _viewButton; // The 3D view, which a conversation can take clicks on.
    HouseMovieView _movie;
    CanvasPanel _scene;
    DialoguePanel _panel;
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

extern std::shared_ptr<GraphicsImage> _591428_endcap;

extern std::array<const HouseAnimDescr, 196> pAnimatedRooms;

extern const IndexedArray<int, HOUSE_TYPE_WEAPON_SHOP, HOUSE_TYPE_DARK_GUILD> itemAmountInShop;

extern std::vector<HouseNpcDesc> houseNpcs;
// TODO(captainurist): move into GUIWindow_House. Which NPC the party talks to is the house window's state.
extern int currentHouseNpc;
