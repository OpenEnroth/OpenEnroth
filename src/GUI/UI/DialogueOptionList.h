#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "GUI/GUIDialogues.h"
#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/ListEntryButton.h"
#include "GUI/Widgets/ListPanel.h"

#include "Library/Color/Color.h"
#include "Library/Signals/Signal.h"
#include "Library/Geometry/Point.h"

/**
 * How the options of a dialogue are stacked.
 */
enum class DialogueOptionSpacing {
    DIALOGUE_OPTIONS_SPREAD,        // Over the height of the list with a limited space between them, like a menu.
    DIALOGUE_OPTIONS_DENSE,         // One after another from the top, like a list of prices.
};
using enum DialogueOptionSpacing;

/**
 * Options of a dialogue from top to bottom, each a button with its text centered and wrapped in it.
 *
 * The current option follows the mouse, and the dialog select key clicks it. The first shown option is the current one
 * to begin with. A hidden option is a disabled item of the list. When the current option becomes one later, the arrow
 * keys still start from it, as vanilla's keys stay on a hidden topic.
 *
 * A right press on a skill that the active character can learn there opens the skill's popup.
 */
class DialogueOptionList : public ListPanel, public PopupSource {
 public:
    explicit DialogueOptionList(DialogueOptionSpacing spacing = DIALOGUE_OPTIONS_SPREAD);
    virtual ~DialogueOptionList() override;

    /**
     * @param color                     Color of the options' texts.
     * @param currentColor              Color of the current option's text.
     */
    void setColors(Color color, Color currentColor);

    /**
     * @param shown                     Whether the status bar shows an option's text while the mouse is over it.
     */
    void setTextAsHint(bool shown) {
        _textAsHint = shown;
    }

    [[nodiscard]] bool textAsHint() const {
        return _textAsHint;
    }

    /**
     * Replaces the options. All of them are shown until `setTexts()` hides some, and the first shown one is the current
     * one.
     *
     * @param idPrefix                  Ids of the buttons are the prefix and the option's index.
     * @param topics                    Topic of each option.
     */
    void setOptions(std::string_view idPrefix, const std::vector<DialogueId> &topics);

    /**
     * Gives the options their texts, and shows the ones that have one. A hidden option takes no room and no input.
     *
     * @param texts                     Text of each option, or an empty text for an option to hide.
     */
    void setTexts(const std::vector<std::string> &texts);

    /**
     * @return                          Signal of a click on an option, with its topic, emitted where the click is
     *                                  handled. A slot can replace the options.
     */
    [[nodiscard]] SignalView<DialogueId> topicClicked() {
        return _topicClicked.view();
    }

    [[nodiscard]] DialogueId topic(int index) const {
        return _options[index]->topic;
    }

    /**
     * @param point                     Point in the interface.
     * @return                          Topic of the option whose button takes the mouse at the point, or none.
     */
    [[nodiscard]] std::optional<DialogueId> topicAt(Pointi point);

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 private:
    struct Option {
        ListEntryButton button;
        Label label;
        DialogueId topic = DIALOGUE_NULL;
        bool shown = true;
    };

    /**
     * Gives the shown options and the space around them their rows.
     */
    void updateRows();

    void updateColors();

 private:
    DialogueOptionSpacing _spacing;
    Color _color;
    Color _currentColor;
    bool _textAsHint = false;
    bool _needsCurrent = false; // Whether the next `setTexts()` that shows an option makes the first shown one current.
    std::vector<std::unique_ptr<Option>> _options;
    Signal<DialogueId> _topicClicked;
};
