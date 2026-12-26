#include "SpellRows.h"

#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"

#include "Library/Color/ColorTable.h"

#include "Popup.h"

void addSpellRow(Popup *popup, GridWidget *grid, std::string name, Color color, std::string value) {
    GUIFont *font = assets->pFontComic.get();
    int row = grid->grid()->rowCount();
    Label *valueLabel = popup->makeLabel(font, colorTable.White, std::move(value));
    grid->addChild(popup->makeLabel(font, color, std::move(name)), row, 0);
    grid->addChild(valueLabel, row, 1);
    grid->setAlignment(valueLabel, CELL_END, CELL_FILL);
}

GridWidget *makeSpellGrid(Popup *popup) {
    GridWidget *result = popup->make<GridWidget>();
    result->layout()->setMargins({40, 0, 8, 0});
    result->grid()->setColumn(1, {.stretch = 1});
    return result;
}
