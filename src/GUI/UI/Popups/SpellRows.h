#pragma once

#include <string>

#include "Library/Color/Color.h"

class GridWidget;
class Popup;

/**
 * Adds a row at the bottom of a grid for a spell that's active, with a value in the second column.
 *
 * @param popup                         Popup that owns the row's labels.
 * @param grid                          Grid of the popup, with two columns.
 * @param name                          Name of the spell.
 * @param color                         Color of the name.
 * @param value                         Time that the spell has left, or another value.
 */
void addSpellRow(Popup *popup, GridWidget *grid, std::string name, Color color, std::string value);

/**
 * Makes the grid of a popup that `addSpellRow()` fills.
 *
 * @param popup                         Popup that owns the grid.
 * @return                              The grid, indented on both sides.
 */
GridWidget *makeSpellGrid(Popup *popup);
