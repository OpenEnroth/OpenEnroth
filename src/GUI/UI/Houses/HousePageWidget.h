#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "GUI/GUIDialogues.h"
#include "GUI/UI/Dialogue/ColumnPageWidget.h"
#include "GUI/UI/Dialogue/TopicListWidget.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/LineEdit.h"

#include "Library/Color/Color.h"

class GUIFont;

/**
 * Text that a page of a house shows in place of its content, like the reason why the house does nothing for the active
 * character, or what the shopkeeper says about the item under the mouse.
 */
struct HouseNotice {
    std::string text;
    Color color;
};

/**
 * Page of a house's column, a level of the conversation that Escape goes back from. The parts of its content are one
 * under another, in the middle of what the portrait and the name leave.
 */
class HousePageWidget : public ColumnPageWidget {
 public:
    /**
     * @param dialogue                  Topic that the page is for, `DIALOGUE_MAIN` for the topics of whoever the party
     *                                  talks to, or `DIALOGUE_NULL` when it doesn't talk to anyone yet.
     */
    explicit HousePageWidget(DialogueId dialogue);
    virtual ~HousePageWidget() override;

    [[nodiscard]] DialogueId dialogue() const {
        return _dialogue;
    }

    /**
     * @param part                      Widget to add under the others, as high as it needs to be.
     */
    void addPart(Widget *part);

    /**
     * @param part                      Widget to add under the others, which takes all the room that they leave.
     */
    void addStretchingPart(Widget *part);

    /**
     * Adds a text.
     *
     * @param text                      Gives the text, whenever the page is brought up to date. An empty one takes no
     *                                  room.
     * @param color                     Color of the text.
     * @param font                      Font of the text, Arrus when null.
     */
    void addText(std::function<std::string()> text, Color color, GUIFont *font = nullptr);

    /**
     * Adds a list of topics and gives it the focus. A page can have one.
     *
     * @param idPrefix                  Ids of the topics' buttons, see `TopicListWidget::setOptions()`.
     * @param topics                    The topics.
     * @param spacing                   How they are stacked. Spread ones take all the room that the other parts leave.
     * @return                          The list, which is `topics()` from now on.
     */
    TopicListWidget *addTopics(std::string_view idPrefix, const std::vector<DialogueId> &topics, DialogueOptionSpacing spacing);

    /**
     * @return                          The page's list of topics, or null.
     */
    [[nodiscard]] TopicListWidget *topics() {
        return _topics.get();
    }

    [[nodiscard]] const TopicListWidget *topics() const {
        return _topics.get();
    }

    /**
     * Adds a field for an amount of gold. A page can have one.
     *
     * @return                          The field, which is `amount()` from now on.
     */
    LineEdit *addAmount();

    /**
     * @return                          The page's field for an amount of gold, or null.
     */
    [[nodiscard]] const LineEdit *amount() const {
        return _amount.get();
    }

    /**
     * @param notice                    What to show in place of the content, or none to show the content.
     */
    void setNotice(const std::optional<HouseNotice> &notice);

    /**
     * Asks for the texts again, see `addText()`.
     */
    void updateTexts();

 private:
    struct Text {
        Label label;
        std::function<std::string()> text;
    };

    DialogueId _dialogue;
    GridWidget _parts; // The first and the last row are the room above and below the parts.
    int _partCount = 0;
    std::vector<std::unique_ptr<Text>> _texts;
    std::unique_ptr<TopicListWidget> _topics;
    std::unique_ptr<LineEdit> _amount;
    Label _notice;
};
