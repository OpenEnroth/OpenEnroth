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
#include "GUI/Widgets/ListItemButton.h"
#include "GUI/Widgets/ListPanel.h"

#include "Library/Color/Color.h"
#include "Library/Signals/Signal.h"

/**
 * How the options of a dialogue are stacked in the text box of the right column.
 */
enum class DialogueOptionSpacing {
    DIALOGUE_OPTIONS_SPREAD,        // Centered in the box with up to 32 art pixels between them, like a menu.
    DIALOGUE_OPTIONS_DENSE,         // One after another from the top shift down, like a list of prices.
};
using enum DialogueOptionSpacing;

/**
 * Where the options of a house or an NPC dialogue go and how they look.
 */
struct DialogueOptionStyle {
    int gap = 6;                    // Art pixels between an option's text and the next option's spacing, when spread.
    int buttonMargin = 6;           // Art pixels that an option's button is taller than its text, half above and half below.
    Color color;                    // Color of an option that isn't the current one.
    Color currentColor;             // Color of the current option.
    bool textAsHint = false;        // Whether the status bar shows an option's text while the mouse is over it.
};

/**
 * Options of a dialogue in the text box of the right column, each a button with its text wrapped in the box. The panel
 * is 172 by 352 art pixels, the size of vanilla's top part of the column. The text is centered in the 144 pixels of the
 * box from x 16, and the buttons cover the same 144 pixels, as tall as the text and a margin and centered on the text.
 *
 * The current option follows the mouse, and the dialog select key clicks it. An option that's hidden or has an empty
 * text is a disabled item of the list. When the current option becomes one, the arrow keys still start from it, as
 * vanilla's keys stay on a hidden topic.
 *
 * A right press on a skill that the active character can learn there opens the skill's popup.
 */
class DialogueOptionList : public ListPanel, public PopupSource {
 public:
    DialogueOptionList();
    virtual ~DialogueOptionList() override;

    /**
     * Replaces the options. All of them are shown, and the first one is the current one.
     *
     * @param idPrefix                  Ids of the buttons are the prefix and the option's index.
     * @param topics                    Topic of each option.
     */
    void setOptions(std::string_view idPrefix, const std::vector<DialogueId> &topics);

    /**
     * Gives the options their texts, and shows the ones that have one. A hidden option takes no room and no input. One
     * with an empty text keeps its place, where only a click finds it.
     *
     * @param texts                     Text of each option, or none for an option to hide.
     */
    void setTexts(const std::vector<std::optional<std::string>> &texts);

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

    [[nodiscard]] bool hasShownOptions() const;

    /**
     * @param point                     Point in the interface.
     * @return                          Topic of the option whose button takes the mouse at the point, or none.
     */
    [[nodiscard]] std::optional<DialogueId> topicAt(Pointi point);

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

    /**
     * Lays the shown options out. The current one is drawn in the style's `currentColor`.
     *
     * @param style                     Margins and colors of the options.
     * @param spacing                   How the options are stacked.
     * @param topShift                  Art pixels the options start further down. With dense spacing, the y where the
     *                                  first option starts.
     */
    void layOut(const DialogueOptionStyle &style, DialogueOptionSpacing spacing = DIALOGUE_OPTIONS_SPREAD, int topShift = 0);

 private:
    struct Option {
        ListItemButton button;
        Label label;
        DialogueId topic = DIALOGUE_NULL;
        bool shown = true;
    };

 private:
    std::vector<std::unique_ptr<Option>> _options;
    Signal<DialogueId> _topicClicked{this};
};
