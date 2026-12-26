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
};

class GUIWindow_IndoorEntryExit : public GUIWindow_Transition {
 public:
    GUIWindow_IndoorEntryExit(HouseId transitionHouse, uint32_t exit_pic_id, const MapDestination &destination, std::string_view locationName,
                              EvtContinuation continuation);
    virtual ~GUIWindow_IndoorEntryExit() {}

    virtual void Update() override;

    /**
     * @return                          Where the party goes if the player confirms.
     */
    [[nodiscard]] const MapDestination &destination() const { return _destination; }

    /**
     * @return                          Event paused on this dialogue, to resume if the party stays where it is.
     */
    [[nodiscard]] EvtContinuation continuation() const { return _continuation; }

    std::string _mapName = "";
    int _transitionStringId = 0;

 private:
    MapDestination _destination;
    EvtContinuation _continuation;
};

/**
 * Takes the party to the neighboring map, which takes days and food. The party rests and heals on the way, and gets
 * weak if it's short of food. A party that flies, except underwater, or one at an edge with no map behind it, is moved
 * back inside the map's bounds instead.
 */
void travelByFoot();

/**
 * Closes the question whether to leave the map, and moves the party back inside the map's bounds.
 */
void cancelTravelByFoot();

/**
 * Closes the question whether to enter or leave a place, and does what the party said yes to.
 *
 * @param destination                   Where the party goes, or no map to stay on this one.
 * @param continuation                  Event to resume if the party stays where it is.
 */
void enterOrLeave(MapDestination destination, EvtContinuation continuation);

void cancelIndoorEntryExit();
