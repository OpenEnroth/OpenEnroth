#pragma once

#include <memory>
#include <string>

#include "Engine/Evt/EvtContinuation.h"
#include "Engine/MapEnums.h"
#include "Engine/PartyPlacement.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIHouseEnums.h"

class GUIWindow_Transition : public GUIWindow {
 public:
    GUIWindow_Transition(WindowType windowType, ScreenType screenType);
    virtual ~GUIWindow_Transition();

    /**
     * Takes the party to the place if it can go there. Destroys this window.
     */
    virtual void confirm() = 0;

    /**
     * Stays where the party is. Destroys this window.
     */
    virtual void cancel() = 0;

 protected:
    void createButtons(const std::string &okHint, const std::string &cancelHint, UIMessageType confirmMsg, UIMessageType cancelMsg);

    std::shared_ptr<GraphicsImage> _dialogueBackground;
    std::shared_ptr<GraphicsImage> _transitionIcon;
};

class GUIWindow_Travel : public GUIWindow_Transition {
 public:
    GUIWindow_Travel();
    virtual ~GUIWindow_Travel() {}

    virtual void Update() override;
    virtual void confirm() override;
    virtual void cancel() override;
};

class GUIWindow_IndoorEntryExit : public GUIWindow_Transition {
 public:
    GUIWindow_IndoorEntryExit(HouseId transitionHouse, uint32_t exit_pic_id, const MapDestination &destination, std::string_view locationName,
                              EvtContinuation continuation);
    virtual ~GUIWindow_IndoorEntryExit() {}

    virtual void Update() override;
    virtual void confirm() override;
    virtual void cancel() override;

    std::string _mapName = "";
    int _transitionStringId = 0;

 private:
    MapDestination _destination; // Where the party goes if the player confirms.
    EvtContinuation _continuation; // Event paused on this dialogue, to resume if the player confirms and there's nowhere to go.
};
