#pragma once

#include <memory>
#include <string>

#include "Engine/Objects/ItemEnums.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"
#include "Library/Image/Image.h"

struct Item;

/**
 * Widget tree of a screen that vanilla popups are drawn over.
 */
class PopupHost {
 public:
    virtual ~PopupHost() = default;

    /**
     * @return                          How far popups move from where vanilla draws them on its 640x480 screen.
     */
    [[nodiscard]] virtual Pointi popupOffset() const = 0;
};

/**
 * @return                              `PopupHost::popupOffset()` of the active tree, or zero for a tree that isn't
 *                                      one.
 */
[[nodiscard]] Pointi GameUI_PopupOffset();

/**
 * Draws vanilla's popup art: parchment, and the stone border of the party's skin over it.
 *
 * @param area                          Where the popup is.
 */
void drawPopupArt(const Recti &area);

/**
 * @param size                          Size of the frame, at least as large as its four corners together.
 * @return                              The border of popups in the party's alignment skin, transparent inside. Its
 *                                      stone is 7 units thick, and on the right it leaves the outermost column empty.
 */
[[nodiscard]] RgbaImage composePopupFrame(Sizei size);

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
