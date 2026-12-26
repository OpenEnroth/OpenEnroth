#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "Engine/Evt/EvtContinuation.h"
#include "Engine/MapEnums.h"
#include "Engine/PartyPlacement.h"
#include "Engine/Data/HouseEnums.h"

#include "GUI/Screen.h"
#include "GUI/UI/ColumnPageWidget.h"
#include "GUI/UI/HouseMovieWidget.h"
#include "GUI/UI/GameScreen/InGameScreen.h"
#include "GUI/UI/GameScreen/RightColumnWidget.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/UI/YesNoWidget.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/ImageWidget.h"

/**
 * Whether the picture of a place is in a portrait frame.
 */
enum class TransitionIconFrame {
    TRANSITION_ICON_FRAMED,
    TRANSITION_ICON_UNFRAMED,
};
using enum TransitionIconFrame;

/**
 * Question whether to leave for another place: the place's picture and the question in the right column, Yes and No
 * over the four buttons, and the place's movie or the world in the 3D view, where a click says yes too.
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

class TravelScreen : public TransitionScreen {
 public:
    TravelScreen();
    virtual ~TravelScreen() override = default;

    /**
     * Stays where the party is, inside the map's bounds. Closes the screen.
     */
    virtual void escape() override;

 private:
    virtual void confirm() override;
};

class EntryExitScreen : public TransitionScreen {
 public:
    EntryExitScreen(HouseId transitionHouse, uint32_t exit_pic_id, const MapDestination &destination, std::string_view locationName,
                              EvtContinuation continuation);
    virtual ~EntryExitScreen() override = default;

    /**
     * Closes the screen, and the party stays where it is. Somebody who was told to leave the party in the conversation
     * before leaves now, see `npcIdToDismissAfterDialogue`.
     */
    virtual void escape() override;

    std::string _mapName = "";
    int _transitionStringId = 0;

 private:
    virtual void confirm() override;

 private:
    MapDestination _destination; // Where the party goes if the player confirms.
    EvtContinuation _continuation; // Event paused on this dialogue, to resume if the party stays where it is.
};
