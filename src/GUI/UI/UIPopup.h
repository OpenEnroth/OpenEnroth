#pragma once

#include <memory>
#include <string>
#include <utility>

#include "Engine/Pid.h"

#include "Library/Geometry/Point.h"

void DrawPopupWindow(int uX, int uY, int uWidth, int uHeight);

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
extern std::shared_ptr<GraphicsImage> messagebox_corner_x;      // 5076AC
extern std::shared_ptr<GraphicsImage> messagebox_corner_y;      // 5076B4
extern std::shared_ptr<GraphicsImage> messagebox_corner_z;      // 5076A8
extern std::shared_ptr<GraphicsImage> messagebox_corner_w;      // 5076B0
extern std::shared_ptr<GraphicsImage> messagebox_border_top;    // 507698
extern std::shared_ptr<GraphicsImage> messagebox_border_bottom; // 5076A4
extern std::shared_ptr<GraphicsImage> messagebox_border_left;   // 50769C
extern std::shared_ptr<GraphicsImage> messagebox_border_right;  // 5076A0

extern bool holdingMouseRightButton;
extern bool rightClickItemActionPerformed;
extern bool identifyOrRepairReactionPlayed;
extern std::pair<Pid, int> lastMonsterInspection; // Monster and active character. The popup is drawn on every frame, but the character comments only when these change.
