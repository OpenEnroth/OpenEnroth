#pragma once

class Gui;
class PopupFilter;

/**
 * @return                              The interface of the program, with the pages of its screens. The program makes
 *                                      it before the first screen, see `GameStarter`.
 */
[[nodiscard]] Gui *gui();

/**
 * @param gui                           The interface that `gui()` returns from now on, or null.
 */
void setGui(Gui *gui);

/**
 * @return                              The popups of the right mouse button. The program makes them with `gui()`.
 */
[[nodiscard]] PopupFilter *popupFilter();

/**
 * @param popupFilter                   The popups that `popupFilter()` returns from now on, or null.
 */
void setPopupFilter(PopupFilter *popupFilter);
