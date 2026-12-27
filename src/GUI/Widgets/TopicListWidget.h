#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/GUIDialogues.h"

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/Label.h"
#include "GUI/Toolkit/ListWidget.h"

#include "Library/Color/Color.h"
#include "Library/Geometry/Point.h"
#include "Library/Signals/Signal.h"

#include "PopupSource.h"

/**
 * How the topics of a dialogue are stacked.
 */
enum class TopicSpacing {
    TOPICS_SPREAD, // Over the height of the list with a limited space between them, like a menu.
    TOPICS_DENSE, // One after another from the top, like a list of prices.
};
using enum TopicSpacing;

/**
 * Topics of a dialogue from top to bottom, each a button with its text centered and wrapped in it.
 *
 * The current topic follows the mouse, and the dialog select key clicks it. The first topic is the current one to begin
 * with. While the current topic is hidden, the next shown one takes its place.
 *
 * A right press on a skill that the active character can learn there opens the skill's popup.
 */
class TopicListWidget : public ListWidget, public PopupSource {
 public:
    explicit TopicListWidget(TopicSpacing spacing = TOPICS_SPREAD);
    virtual ~TopicListWidget() override;

    /**
     * @param color                     Color of the topics' texts.
     * @param currentColor              Color of the current topic's text.
     */
    void setColors(Color color, Color currentColor);

    /**
     * @param shown                     Whether the status bar shows a topic's text while the mouse is over it.
     */
    void setTextAsHint(bool shown) {
        _textAsHint = shown;
    }

    /**
     * Replaces the topics. All of them are shown until `setTexts()` hides some, and the first shown one is the current
     * one.
     *
     * @param idPrefix                  Ids of the buttons are the prefix and the topic's index.
     * @param topics                    The topics from top to bottom.
     */
    void setTopics(std::string_view idPrefix, const std::vector<DialogueId> &topics);

    /**
     * Gives the topics their texts, and shows the ones that have one. A hidden topic takes no room and no input.
     *
     * @param texts                     Text of each topic, or an empty text for a topic to hide.
     */
    void setTexts(const std::vector<std::string> &texts);

    /**
     * @return                          Signal of a click on a topic, emitted where the click is handled. A slot can
     *                                  replace the topics.
     */
    [[nodiscard]] Signal<DialogueId> &topicClicked() {
        return _topicClicked;
    }

    [[nodiscard]] DialogueId topic(int index) const {
        return _topics[index]->id;
    }

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 private:
    struct Topic {
        Button button;
        Label label;
        DialogueId id = DIALOGUE_NULL;
        bool shown = true;
    };

    /**
     * @param point                     Point in the interface.
     * @return                          Topic whose button takes the mouse at the point, or none.
     */
    [[nodiscard]] std::optional<DialogueId> topicAt(Pointi point);

    /**
     * Gives the shown topics and the space around them their rows.
     */
    void updateRows();

    void updateColors();

 private:
    TopicSpacing _spacing;
    Color _color;
    Color _currentColor;
    bool _textAsHint = false;
    std::vector<std::unique_ptr<Topic>> _topics;
    int _hiddenIndex = -1; // Topic that the player was on until it got hidden. It's the current one again once it's shown, unless the player has moved on.
    Signal<DialogueId> _topicClicked;
};
