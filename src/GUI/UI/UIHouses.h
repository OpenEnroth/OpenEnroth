#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/Tables/HouseTable.h"
#include "Engine/MapEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/DialogueOptionList.h"
#include "GUI/UI/DialoguePanel.h"
#include "GUI/UI/HouseMovieView.h"
#include "GUI/UI/InventoryGrid.h"
#include "GUI/UI/NpcPortrait.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Picture.h"

#include "Utility/IndexedArray.h"

#include "UIHouseEnums.h"

// Right hand side dialogue writing constants
constexpr int SIDE_TEXT_BOX_WIDTH = 144;
constexpr int SIDE_TEXT_BOX_POS_X = 484;
constexpr int SIDE_TEXT_BOX_POS_Z = 334;
constexpr int SIDE_TEXT_BOX_POS_Y = 113;
constexpr int SIDE_TEXT_BOX_BODY_TEXT_HEIGHT = 174;
constexpr int SIDE_TEXT_BOX_BODY_TEXT_OFFSET = 138;
constexpr int SIDE_TEXT_BOX_MAX_SPACING = 32;

void BackToHouseMenu();

/**
 * @offset 0x4BCACC
 */
void selectProprietorDialogueOption(DialogueId option);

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
 * is queued to close. Also clears the message queue.
 *
 * @return                              Whether there is more to back out of. In a house with one NPC, the call
 *                                      that deselects it already returns `false`. With several NPCs it returns
 *                                      `true`, and the next call `false`.
 */
bool houseDialogueGoBack();

/**
 * Backs the house dialogue all the way out, to the house screen with no speaker selected. Doesn't leave the house.
 * Clears the message queue, so a message that should leave the house goes in after the call.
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

void selectHouseNPCDialogueOption(DialogueId topic);

/**
 * @offset 0x4B4224
 */
void updateHouseNPCTopics(int npc);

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
 * Topics of a conversation in a house and the button that ends it, over the house's window. It keeps the keyboard's
 * place in the topics. The house's window gives the topics their texts every frame.
 */
class GUIWindow_HouseDialogue : public GameScreenOverlay {
 public:
    GUIWindow_HouseDialogue();
    virtual ~GUIWindow_HouseDialogue() override;

    /**
     * Replaces the topics.
     *
     * @param idPrefix                  Ids of the topics' buttons are the prefix and the topic's index.
     * @param message                   Message the topics post with their topic.
     * @param topics                    The topics.
     */
    void setTopics(std::string_view idPrefix, UIMessageType message, const std::vector<DialogueId> &topics);

    [[nodiscard]] DialogueOptionList &options() {
        return _options;
    }

 private:
    Button _exit;
    DialogueOptionList _options;
};

/**
 * Question whether to go through a house into a dungeon, with Yes and No over the four buttons and the dungeon's
 * picture as a button that says yes. The house's window shows the dungeon's name and picture.
 */
class GUIWindow_HouseTransition : public GameScreenOverlay {
 public:
    /**
     * @param hint                      Status bar text over the controls that say yes.
     */
    explicit GUIWindow_HouseTransition(std::string_view hint);
    virtual ~GUIWindow_HouseTransition() override;

 private:
    Button _yes;
    Button _no;
    Button _portrait;
};

/**
 * Inside a house: the house's movie in the 3D view, or the world when it has none, with what the speaker says at the
 * bottom. The right column has the house's name, the people to talk to, and once one is picked, the conversation.
 */
class GUIWindow_House : public GameScreenOverlay {
 public:
    explicit GUIWindow_House(HouseId houseId);
    virtual ~GUIWindow_House() override;

    virtual void Update() override;

    HouseType buildingType() const {
        return houseTable[houseId()].uType;
    }

    HouseId houseId() const {
        return _houseId;
    }

    DialogueId currentDialogue() const {
        return _currentDialogue;
    }

    void setCurrentDialogue(DialogueId dialogue) {
        _currentDialogue = dialogue;
    }

    void houseDialogManager();
    void houseNPCDialogue();
    void initializeProprietorDialogue();
    void initializeNPCDialogue(int npc);
    void initializeNPCDialogueButtons(std::vector<DialogueId> optionList);
    void learnSelectedSkill(Skill skill);
    void reinitDialogueWindow();
    bool checkIfPlayerCanInteract();

    /**
     * Gives the topics of the conversation their texts for the frame being drawn.
     *
     * @param optionsText               Text of each topic, empty for one that isn't shown.
     * @param selectColor               Color of the topic that keyboard navigation or the mouse is on.
     * @param topOptionShift            Units the topics start further down. With dense spacing, the y where the
     *                                  first topic starts.
     * @param denseSpacing              Whether the topics follow one another from the top instead of spreading
     *                                  over the text box.
     */
    void showOptions(const std::vector<std::string> &optionsText, Color selectColor, int topOptionShift = 0, bool denseSpacing = false);

    /**
     * @param point                     Point in units.
     * @return                          Slot of the item on the shop's shelves at the point, or -1 when none is there.
     */
    [[nodiscard]] int shelfItemAt(Pointi point) const;

    /**
     * @return                          Mouse position relative to the first cell of the active character's inventory
     *                                  that a shop shows, in units.
     */
    [[nodiscard]] Pointi inventoryMousePoint() const {
        return _inventory.mousePoint();
    }

    virtual void houseDialogueOptionSelected(DialogueId option);
    virtual void houseSpecificDialogue();
    virtual std::vector<DialogueId> listDialogueOptions();
    virtual void updateDialogueOnEscape();
    virtual void houseScreenClick();
    virtual void playHouseGoodbyeSpeech();

 protected:
    /**
     * Shows a line of text centered in the right column's text box for the frame being drawn.
     *
     * @param y                         Top of the text in the column.
     * @param text                      The text, which can wrap.
     * @param color                     Color of the text.
     */
    void showColumnLine(int y, std::string_view text, Color color);

    /**
     * Shows the number the player types, with a flashing cursor, for the frame being drawn.
     */
    void showColumnInput();

    /**
     * Shows a text centered in a box of the right column's text box for the frame being drawn.
     *
     * @param text                      The text.
     * @param color                     Color of the text.
     * @param top                       Top of the box in the column.
     * @param height                    Height of the box.
     * @param font                      Font of the text, the small one when null.
     */
    void showColumnMessage(std::string_view text, Color color, int top = 101, int height = 212, GUIFont *font = nullptr);

    /**
     * Shows what the speaker says at the bottom of the 3D view for the frame being drawn. An empty text shows nothing.
     *
     * @param text                      What the speaker says.
     */
    void showSpokenText(std::string_view text);

    /**
     * Shows the shop's shelves in the 3D view for the frame being drawn.
     */
    void showShopBackground();

    /**
     * Shows an item on the shelves for the frame being drawn.
     *
     * @param slot                      Slot of the item in the shop, whose picture is `shop_ui_items_in_store[slot]`.
     * @param position                  Top left corner of the picture where vanilla draws it on the 640x480 screen.
     */
    void showShelfItem(int slot, Pointi position);

    /**
     * Shows the active character's inventory in the 3D view for the frame being drawn. A click on it posts
     * `UIMSG_HouseScreenClick`.
     */
    void showInventory();

    void learnSkillsDialogue(Color selectColor);

    HouseId _houseId = HOUSE_INVALID;
    DialogueId _currentDialogue = DIALOGUE_NULL;
    std::shared_ptr<GraphicsImage> _shopBackground; // Only shops and guilds have one.
    int _savedButtonsNum = 0;
    bool _transactionPerformed = false;

 private:
    void hideFrameContent();

    void showNpcHouseNameAndTitle(NPCData *npcData);
    void showNpcHouseGreetingMessage(NPCData *npcData);
    void showNpcHouseDialogueOptions(NPCData *npcData);

 private:
    CanvasPanel *_view = nullptr;
    Picture _background;
    Label _title;
    std::array<NpcPortrait, 6> _portraits;
    std::array<Label, 6> _portraitNames;
    NpcPortrait _speaker;
    Label _speakerName;
    std::array<Label, 3> _lines;
    int _shownLines = 0;
    Label _input;
    Label _cursor;
    Label _message;
    Button _exit;
    Button _viewButton; // The 3D view, which a conversation can take clicks on.
    HouseMovieView _movie;
    Picture _shopShelves;
    std::array<Picture, 12> _shelfItems;
    Picture _leather;
    Picture _inventoryArt;
    Picture _inventoryStrip;
    InventoryGrid _inventory;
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
