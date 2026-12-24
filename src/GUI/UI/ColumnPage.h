#pragma once

#include <memory>

#include "GUI/UI/NpcPortrait.h"
#include "GUI/Widgets/GridPanel.h"
#include "GUI/Widgets/Label.h"

class GraphicsImage;

/**
 * Page of the right column of a conversation, over the column's tablet, see `ScreenColumn::showTablet()`: a title, a
 * portrait and a name one under another, and under them what the page is about. A part without a text or a picture
 * stays empty. Without a portrait, the room under the title is for the rest.
 */
class ColumnPage : public GridPanel {
 public:
    ColumnPage();
    virtual ~ColumnPage() override;

    /**
     * @param portrait                  Picture of whom or what the page is about.
     * @param framed                    Whether the portrait frame is drawn around it.
     */
    void setPortrait(std::shared_ptr<GraphicsImage> portrait, bool framed = true);

    /**
     * @return                          Button that shows the portrait. It's disabled until the page has a use for it.
     */
    [[nodiscard]] Button *portraitButton() {
        return _portrait.button();
    }

    /**
     * @return                          Title, up to two lines in the Create font.
     */
    [[nodiscard]] Label *title() {
        return &_title;
    }

    /**
     * @return                          Name under the portrait, in the Create font and in vanilla's blue for names.
     */
    [[nodiscard]] Label *name() {
        return &_name;
    }

    /**
     * @return                          Panel for the rest of the page, 144 art pixels wide. Its first cell takes all of
     *                                  it.
     */
    [[nodiscard]] GridPanel *content() {
        return &_content;
    }

 private:
    Label _title;
    NpcPortrait _portrait;
    Label _name;
    GridPanel _content;
};
