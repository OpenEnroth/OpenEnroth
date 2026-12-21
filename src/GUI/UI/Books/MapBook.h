#pragma once

#include <string>

#include "GUI/UI/Books/BookMapView.h"
#include "GUI/UI/UIBooks.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Picture.h"

struct GUIWindow_MapBook : public GUIWindow_Book {
    GUIWindow_MapBook();
    virtual ~GUIWindow_MapBook() {}

    virtual void Update() override;

    /**
     * @return                          Hint of the building on the map under the mouse while it's over the pages, or
     *                                  empty.
     */
    [[nodiscard]] std::string hintUnderMouse();

 private:
    void zoomIn();
    void zoomOut();
    void scrollUp();
    void scrollDown();
    void scrollRight();
    void scrollLeft();

    /**
     * Checks the tabs that can't act at the map's zoom and position.
     */
    void updateTabs();

 private:
    Button *_zoomIn = nullptr;
    Button *_zoomOut = nullptr;
    Button *_up = nullptr;
    Button *_down = nullptr;
    Button *_right = nullptr;
    Button *_left = nullptr;
    Picture _frame;
    BookMapView _map;
    Label _coordinates;
};
