#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "GUI/GUIDialogues.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/CanvasPanel.h"

#include "Library/Color/Color.h"
#include "Library/Signals/Signal.h"

/**
 * How the options of a dialogue are stacked in the text box of the right column.
 */
enum class DialogueOptionSpacing {
    DIALOGUE_OPTIONS_SPREAD,        // Centered in the box with up to 32 units between them, like a menu.
    DIALOGUE_OPTIONS_DENSE,         // One after another from the top shift down, like a list of prices.
};
using enum DialogueOptionSpacing;

/**
 * Where the options of a house or an NPC dialogue go and how they look.
 */
struct DialogueOptionStyle {
    int gap = 6;                    // Units between an option's text and the next option's spacing, when spread.
    int buttonMargin = 6;           // Units that an option's button is taller than its text, half above and half below.
    Color color;                    // Color of an option that isn't the current one.
    Color currentColor;             // Color of the current option.
    bool textAsHint = false;        // Whether the status bar shows an option's text while the mouse is over it.
};

/**
 * Options of a dialogue in the text box of the right column, each a button with its text wrapped in the box. The
 * panel is 172 by 352 units, the size of vanilla's top part of the column. The text is centered in the 144 units of
 * the box from x 16, and the buttons cover the same 144 units, as tall as the text and a margin and centered on the
 * text.
 *
 * The list takes the focus as one widget and keeps a current option, as `QListView` keeps its current index. Up and
 * down move it, and so does the mouse when it comes over an option. A hidden list keeps it. A hidden option is never
 * the current one, so the list can have none.
 */
class DialogueOptionList : public CanvasPanel {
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
     * @return                          Index of the current option, or -1 when the list has none.
     */
    [[nodiscard]] int currentOption() const {
        return _currentOption;
    }

    /**
     * @return                          Signal of a click on an option, with its topic, emitted where the click is
     *                                  handled. A slot can replace the options or destroy the list.
     */
    [[nodiscard]] SignalView<DialogueId> topicClicked() {
        return _topicClicked.view();
    }

    [[nodiscard]] Button &button(int index) {
        return _options[index]->button;
    }

    [[nodiscard]] int size() const {
        return static_cast<int>(_options.size());
    }

    [[nodiscard]] DialogueId topic(int index) const {
        return _options[index]->topic;
    }

    [[nodiscard]] bool isOptionShown(int index) const {
        return _options[index]->shown;
    }

    /**
     * @param index                     Index of the option.
     * @param shown                     Whether the option is shown. A hidden one takes no room and no input. Hiding the
     *                                  current option leaves the list without one, as Enter does nothing in vanilla
     *                                  when the topic that the keys start on is hidden.
     */
    void setOptionShown(int index, bool shown);

    /**
     * @param point                     Point in the interface.
     * @return                          Topic of the first shown option whose button takes the mouse at the point, or
     *                                  none.
     */
    [[nodiscard]] std::optional<DialogueId> topicAt(Pointi point) const;

    /**
     * Gives the options their texts and lays them out. The current option is drawn in the style's `currentColor`.
     *
     * @param texts                     Text of each option. The hidden ones' aren't used.
     * @param style                     Margins and colors of the options.
     * @param spacing                   How the options are stacked.
     * @param topShift                  Units the options start further down. With dense spacing, the y where the
     *                                  first option starts.
     */
    void update(const std::vector<std::string> &texts, const DialogueOptionStyle &style,
                DialogueOptionSpacing spacing = DIALOGUE_OPTIONS_SPREAD, int topShift = 0);

    /**
     * Moves the current option with up and down, around the ends and past the hidden options, and clicks it with the
     * dialog select key, Enter by default. Without a current option, down picks the first shown option, up the last
     * one and the dialog select key does nothing, as in vanilla, where the keys then stand on a hidden first topic. A
     * held key does nothing again.
     *
     * @param event                     The press.
     * @return                          Whether the key was one of those, in a list with options.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;

    /**
     * @param event                     The press.
     * @return                          Whether the key is up, down or the dialog select key, in a list with options.
     */
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override;

 private:
    struct Option {
        Button button;
        Label label;
        DialogueId topic = DIALOGUE_NULL;
        bool shown = true;
    };

    /**
     * Makes the next shown option the current one, going around the ends, or the first or the last shown one when the
     * list has none. The current option stays where it is when no other option is shown.
     *
     * @param step                      1 to go down, -1 to go up.
     */
    void stepCurrentOption(int step);

 private:
    std::vector<std::unique_ptr<Option>> _options;
    int _currentOption = -1;
    Signal<DialogueId> _topicClicked{this};
};
