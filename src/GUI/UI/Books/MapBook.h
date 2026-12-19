#pragma once

#include <string>

#include "GUI/UI/UIBooks.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Picture.h"

/**
 * The map on the map book's pages: the area's picture outdoors or its walls in a dungeon, with the party's arrow and
 * the decorations the party has seen.
 */
class BookMapView : public Widget {
 public:
    BookMapView();

    /**
     * @param point                     Point in units from the widget's top left corner. Points past the map's edges
     *                                  are on the map's scale too.
     * @return                          Hint of the building at the point of the map, or empty.
     * @offset 0x444564
     */
    [[nodiscard]] std::string hintAt(Pointi point) const;

    virtual void paint() override;
};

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
