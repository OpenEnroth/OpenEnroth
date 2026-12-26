#pragma once

#include <string>
#include <string_view>

#include "Engine/Data/HouseEnums.h"
#include "Engine/Evt/EvtContinuation.h"
#include "Engine/PartyPlacement.h"

#include "TransitionScreen.h"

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
