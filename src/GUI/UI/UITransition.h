#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "Engine/Evt/EvtContinuation.h"
#include "Engine/MapEnums.h"
#include "Engine/PartyPlacement.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/HouseMovieView.h"
#include "GUI/UI/NpcPortrait.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Picture.h"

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
class GUIWindow_Transition : public GameScreenOverlay {
 public:
    GUIWindow_Transition(WindowType windowType, ScreenType screenType);
    virtual ~GUIWindow_Transition() override;

    [[nodiscard]] virtual GraphicsImage *viewBackdrop() override {
        return _movie.still();
    }

 protected:
    /**
     * Builds the window's widgets. The controls that say yes call `confirm()`, and No calls `cancel()`.
     *
     * @param icon                      Picture of the place.
     * @param frame                     Whether the picture is in a portrait frame.
     * @param okHint                    Status bar text over the controls that say yes.
     * @param cancelHint                Status bar text over No.
     */
    void createButtons(std::shared_ptr<GraphicsImage> icon, TransitionIconFrame frame, const std::string &okHint, const std::string &cancelHint);

    /**
     * @param title                     Name of the place at the top of the column.
     * @param text                      The question, centered in the column's text box.
     */
    void setTexts(std::string_view title, std::string_view text);

 private:
    /**
     * Takes the party to the place if it can go there. Closes the window.
     */
    virtual void confirm() = 0;

    /**
     * Stays where the party is. Closes the window.
     */
    virtual void cancel() = 0;

 private:
    NpcPortrait _icon;
    Label _title;
    Label _text;
    Button _yes;
    Button _no;
    Button _viewButton; // The 3D view, which says yes too.
    HouseMovieView _movie;
};

class GUIWindow_Travel : public GUIWindow_Transition {
 public:
    GUIWindow_Travel();
    virtual ~GUIWindow_Travel() override = default;

    virtual void Update() override;

    /**
     * Stays where the party is, inside the map's bounds. Closes the window.
     *
     * @return                          True.
     */
    virtual bool escape() override;

 private:
    virtual void confirm() override;
    virtual void cancel() override;
};

class GUIWindow_IndoorEntryExit : public GUIWindow_Transition {
 public:
    GUIWindow_IndoorEntryExit(HouseId transitionHouse, uint32_t exit_pic_id, const MapDestination &destination, std::string_view locationName,
                              EvtContinuation continuation);
    virtual ~GUIWindow_IndoorEntryExit() override = default;

    virtual void Update() override;

    /**
     * Stays where the party is, and dismisses the hireling a conversation was dismissing. Closes the window.
     *
     * @return                          True.
     */
    virtual bool escape() override;

    std::string _mapName = "";
    int _transitionStringId = 0;

 private:
    virtual void confirm() override;
    virtual void cancel() override;

 private:
    MapDestination _destination; // Where the party goes if the player confirms.
    EvtContinuation _continuation; // Event paused on this dialogue, to resume if the party stays where it is.
};
