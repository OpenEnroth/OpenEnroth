#pragma once

#include <memory>
#include <string>

#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/ItemEnums.h"

#include "Library/Geometry/Point.h"

struct Item;

/**
 * Part of the game screen that a popup keeps vanilla's distance from, the part the popup is about.
 */
enum class PopupAnchor {
    POPUP_ANCHOR_VIEW, // The screen in the middle of the 3D view, or the 3D view itself.
    POPUP_ANCHOR_PORTRAITS, // The band with the portraits under the 3D view.
    POPUP_ANCHOR_PARTY_INFO, // The panel under the minimap with the hirelings and the party's buffs.
    POPUP_ANCHOR_MINIMAP, // The minimap, the popup keeps its place beside the map's bottom.
};
using enum PopupAnchor;

/**
 * Widget tree of a screen that vanilla popups are drawn over.
 */
class PopupHost {
 public:
    virtual ~PopupHost() = default;

    /**
     * @param anchor                    Part of the screen that the popup keeps vanilla's distance from.
     * @return                          How far popups move from where vanilla draws them on its 640x480 screen.
     */
    [[nodiscard]] virtual Pointi popupOffset(PopupAnchor anchor) const = 0;
};

/**
 * @param anchor                        Part of the screen that the popup keeps vanilla's distance from.
 * @return                              `PopupHost::popupOffset()` of the active tree, or zero for a tree that isn't
 *                                      one.
 */
[[nodiscard]] Pointi GameUI_PopupOffset(PopupAnchor anchor = POPUP_ANCHOR_VIEW);

/**
 * Draws the popup of an item beside the mouse, after the active character tries to identify and repair it.
 *
 * @param inspect_item                  Item to show.
 */
void GameUI_DrawItemInfo(Item *inspect_item);

/**
 * Draws the popup that describes the spell a spellbook teaches.
 *
 * @param spellbook                     The spellbook.
 */
void showSpellbookInfo(ItemId spellbook);

/**
 * @offset 0x00417BB5
 *
 * @param uPlayerID                     Index of the character in the party.
 * @param uPlayerSkillType              The skill.
 * @return                              Text of the skill's popup: its description, then what each mastery gives if
 *                                      the skill has texts for its masteries, then the bonus on top of the skill's
 *                                      level if the character has one.
 */
std::string CharacterUI_GetSkillDescText(int uPlayerID, Skill uPlayerSkillType);

/**
 * If `mousePos` is over a character portrait, uses the picked item on that character and return true. Note that using
 * an item can either consume that item, or display an error string (E.g. "Crossbow can not be used that way").
 *
 * @param mousePos                  Mouse position in 640x480 UI coordinates.
 * @return                          Whether the picked item was consumed.
 */
bool tryUseItemOnPortrait(Pointi mousePos);

/**
 * Right-click dispatcher for the current screen. Called every frame from `GUI_UpdateWindows` while
 * `holdingMouseRightButton` is set, as its last step, so the resulting popup lands on top of every
 * window's `Update()` output.
 *
 * Not every branch is pure rendering. Does potion mixing, identification, repair, plays the monster-id speech reaction.
 *
 * @param mousePos                  Mouse position in 640x480 UI coordinates.
 * @offset 0x00416D62
 */
void UI_OnMouseRightClick(Pointi mousePos);

class GraphicsImage;

extern std::shared_ptr<GraphicsImage> parchment;
extern std::shared_ptr<GraphicsImage> messagebox_corner_x;       // 5076AC
extern std::shared_ptr<GraphicsImage> messagebox_corner_y;       // 5076B4
extern std::shared_ptr<GraphicsImage> messagebox_corner_z;       // 5076A8
extern std::shared_ptr<GraphicsImage> messagebox_corner_w;       // 5076B0
extern std::shared_ptr<GraphicsImage> messagebox_border_top;     // 507698
extern std::shared_ptr<GraphicsImage> messagebox_border_bottom;  // 5076A4
extern std::shared_ptr<GraphicsImage> messagebox_border_left;    // 50769C
extern std::shared_ptr<GraphicsImage> messagebox_border_right;   // 5076A0

extern bool holdingMouseRightButton;
extern bool rightClickItemActionPerformed;
extern bool identifyOrRepairReactionPlayed;
extern bool monsterIdReactionPlayed;
