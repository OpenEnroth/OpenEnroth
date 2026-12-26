#pragma once

#include <optional>
#include <string>

#include "GUI/UI/Books/MapBookWidget.h"
#include "GUI/UI/UIBooks.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/ImageWidget.h"

#include "Library/Geometry/Point.h"

struct MapBookScreen : public BookScreen {
    MapBookScreen();
    virtual ~MapBookScreen() {}

    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 private:
    void zoomIn();
    void zoomOut();
    void scrollUp();
    void scrollDown();
    void scrollRight();
    void scrollLeft();
    void updateTabs();

 private:
    Button *_zoomIn = nullptr;
    Button *_zoomOut = nullptr;
    Button *_up = nullptr;
    Button *_down = nullptr;
    Button *_right = nullptr;
    Button *_left = nullptr;
    ImageWidget _frame;
    MapBookWidget _map;
    Label _coordinates;
};
