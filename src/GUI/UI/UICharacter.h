#pragma once

#include <initializer_list>
#include <vector>
#include <string>
#include <string_view>
#include <memory>

#include "Engine/HitMap.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Objects/CharacterEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Slider.h"

/**
 * The character screen over the game screen: the stats, skills, inventory or awards page in the middle of the 3D
 * view, and the paperdoll in the right column. It also shows the inventory over shops.
 */
class GUIWindow_CharacterRecord : public GameScreenOverlay {
 public:
    explicit GUIWindow_CharacterRecord(ScreenType screen);
    virtual ~GUIWindow_CharacterRecord() override;

    virtual void Update() override;

    void ShowStatsTab();
    void ShowSkillsTab();
    void ShowInventoryTab();
    void ShowAwardsTab();
    void ToggleRingsOverlay();
    void clickAwardsUp();
    void clickAwardsDown();

    /**
     * @param offset                    Where the scroll bar was clicked, in units from its top.
     */
    void clickAwardsScroll(int offset);

    /**
     * Closes the window once the pressed exit button has been drawn.
     */
    void exitButtonPressed();

 protected:
    void CharacterUI_StatsTab_Draw(Character *);
    void CharacterUI_SkillsTab_Draw(Character *);

    /**
     * @offset 0x41A000
     */
    void CharacterUI_AwardsTab_Draw(Character *);
    void CharacterUI_SkillsTab_CreateButtons();

    /**
     * @offset 0x419100
     */
    void fillAwardsData();
    std::string getAchievedAwardsString(int idx);

 private:
    /**
     * Button of a skill on the skills page.
     */
    struct SkillButton {
        Skill skill;
        int y = 0; // Of the row in vanilla coordinates.
        std::unique_ptr<Button> button;
    };

    /**
     * @return                          How far the paperdoll is from its vanilla place.
     */
    [[nodiscard]] Pointi paperdollOffset();

    /**
     * Draws the rows of a group of skills on the skills page.
     *
     * @param player                    Character whose skills they are.
     * @param x                         Left edge of the rows in vanilla coordinates.
     * @param y                         Top of the group's header in vanilla coordinates.
     * @param skills                    Skills of the group.
     * @param rightMargin               Where the levels are right-justified, from the right edge of the screen.
     * @param groupName                 Header of the group.
     * @return                          Top of the group's last row.
     */
    int drawSkillTable(Character *player, int x, int y, const std::initializer_list<Skill> skills, int rightMargin,
                       std::string_view groupName);

    void releaseSkillButtons();
    void showAwardsScrollBar(bool shown);
    void placeDetailButton();

 private:
    int _awardsCharacterId = -1;
    int _startAwardElem = 0;
    int _scrollableAwardSteps = 0;
    bool _awardLimitReached = false;
    std::vector<AwardId> _achievedAwardsList;
    int _skillsCharacterId = -1; // Whose skill buttons are made, or -1.
    UIMessageType _pendingMessage = UIMSG_0; // Posted once the pressed button is drawn.

    Button _page; // Takes the clicks of the stats and inventory pages.
    Button _around; // Takes them around the page, like vanilla's button over the top left of the screen did.
    Button _statsTab;
    Button _skillsTab;
    Button _inventoryTab;
    Button _awardsTab;
    Button _exit;
    std::vector<SkillButton> _skills;
    Button _awardsUp;
    Button _awardsDown;
    Slider _awardsScroll;
    Button _doll;
    Button _detail;
};

bool ringscreenactive();

class GraphicsImage;
extern std::shared_ptr<GraphicsImage> ui_character_skills_background;
extern std::shared_ptr<GraphicsImage> ui_character_awards_background;
extern std::shared_ptr<GraphicsImage> ui_character_stats_background;
extern std::shared_ptr<GraphicsImage> ui_character_inventory_background;
extern std::shared_ptr<GraphicsImage> ui_character_inventory_background_strip;
extern std::shared_ptr<GraphicsImage> ui_character_inventory_paperdoll_background;

extern std::array<std::shared_ptr<GraphicsImage>, 16> paperdoll_dbrds;

extern HitMap<int> equipmentHitMap;
