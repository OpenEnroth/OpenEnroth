#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/ImageWidget.h"
#include "GUI/Toolkit/Label.h"
#include "GUI/Widgets/ColumnPageWidget.h"
#include "GUI/Widgets/HouseMovieWidget.h"
#include "GUI/Widgets/RightColumnWidget.h"
#include "GUI/Widgets/YesNoWidget.h"

#include "InGameScreen.h"

/**
 * Whether the picture of a place is in a portrait frame.
 */
enum class TransitionIconFrame {
    TRANSITION_ICON_FRAMED,
    TRANSITION_ICON_UNFRAMED,
};
using enum TransitionIconFrame;

/**
 * Question whether to leave for another place, with the place's picture and the question in the right column, Yes and
 * No over the four buttons, and the place's movie or the world in the 3D view, where a click says yes too.
 */
class TransitionScreen : public InGameScreen {
 public:
    explicit TransitionScreen(ScreenType screenType);
    virtual ~TransitionScreen() override;

    virtual void updateWidgets() override;

 protected:
    /**
     * Builds the screen's widgets. The controls that say yes call `confirm()`, and No calls `escape()`.
     *
     * @param icon                      Picture of the place.
     * @param frame                     Whether the picture is in a portrait frame.
     * @param okHint                    Status bar text over the controls that say yes.
     * @param cancelHint                Status bar text over No.
     */
    void createButtons(std::shared_ptr<GraphicsImage> icon, TransitionIconFrame frame, const std::string &okHint, const std::string &cancelHint);

    /**
     * @param title                     Name of the place at the top of the column.
     * @param text                      The question, centered in the rest of the column.
     */
    void setTexts(std::string_view title, std::string_view text);

 private:
    /**
     * Takes the party to the place if it can go there. Closes the screen.
     */
    virtual void confirm() = 0;

 private:
    RightColumnWidget _column;
    ColumnPageWidget _question;
    Label _text;
    YesNoWidget _answers{"Transition"};
    Button _viewButton; // The 3D view, which says yes too.
    HouseMovieWidget _movie;
};
